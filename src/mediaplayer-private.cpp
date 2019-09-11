/*
 * Copyright (c) 2018-2019, The Linux Foundation. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 *       copyright notice, this list of conditions and the following
 *       disclaimer in the documentation and/or other materials provided
 *       with the distribution.
 *     * Neither the name of The Linux Foundation nor the names of its
 *       contributors may be used to endorse or promote products derived
 *       from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "mediaplayer-private.h"
#include <adk/mediaplayer.h>
#include <cmath>

#define TMP_PATH "/tmp"

#include <syslog.h>
#include <fstream>

/* WakeLock macros*/
#define MAX_WAKE_LOCK_COMMAND_STRING 100
#define WAKELOCK_NO_TIMEOUT 0
#define WAKELOCK_RELEASE_AFTER_3_SEC 3000000000

namespace adk {

MediaPlayerPrivate::MediaPlayerPrivate() {
    config_ = adk::config::Config::Create(CONFIG_FILENAME);
}

MediaPlayerPrivate::~MediaPlayerPrivate() {
    if (pipeline)
        gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_NULL);

    g_main_loop_quit(main_loop);

    // Wait until the thread has actually shut down
    thread.join();

    g_main_loop_unref(main_loop);

    g_main_context_unref(thread_main_context);

    DBusDeinit();

    g_source_destroy(source);
    g_source_unref(source);

    if (appsrc)
        gst_object_unref(appsrc);

    if (pipeline)
        gst_object_unref(GST_OBJECT(pipeline));

    ClearMetadata();
}

void MediaPlayerPrivate::WakeLockToggle(bool lock, std::string lock_name, int delay_ms) {
    if (lock_name.empty())
        return;

    syslog(LOG_INFO, "Wakelock: %s, status:%s, timeout:%ums \n",
        lock_name.c_str(), lock ? "lock" : "unlock", delay_ms);

    long long delay = delay_ms * 1000000ll;
    std::ofstream wakelock_file;
    wakelock_file.open("/sys/power/wake_lock");

    if (lock) {
        if (delay != WAKELOCK_NO_TIMEOUT) {
            wakelock_file << lock_name << " " << delay << std::endl;
        } else {
            wakelock_file << lock_name << std::endl;
        }
    } else {
        // acquire lock permanently
        wakelock_file << lock_name << std::endl;
        // acquire lock using 3 sec timeout in order to release it.
        wakelock_file << lock_name << " " << WAKELOCK_RELEASE_AFTER_3_SEC
                      << std::endl;
    }

    if (wakelock_file.bad())
        syslog(LOG_INFO, "Failed to acquire %s %s \n", lock_name.c_str(),
            lock ? "lock" : "unlock");
    else
        syslog(LOG_INFO, "Success to acquire %s %s\n", lock_name.c_str(),
            lock ? "lock" : "unlock");

    wakelock_file.close();
}

void MediaPlayerPrivate::SystemWakeLockToggle(bool lock) {
    std::string lock_name = "mediaplayer_" + app_name;

    if (lock) {
        WakeLockToggle(true, lock_name, 0);
    } else {
        WakeLockToggle(false, lock_name, 0);
    }
}

MediaPlayer::State MediaPlayerPrivate::StateToEnum(GstState state) {
    switch (state) {
        case GST_STATE_PLAYING:
            return MediaPlayer::State::Playing;

        case GST_STATE_PAUSED:
            return MediaPlayer::State::Paused;

        case GST_STATE_NULL:
            return MediaPlayer::State::Stopped;

        default:
            return MediaPlayer::State::Stopped;
    }
}

void MediaPlayerPrivate::MetadataChanged() {
    if (onMetadataChanged) {
        onMetadataChanged();
    }

    if (d_bus && player_slot) {
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "Metadata", NULL);
    }
}

void MediaPlayerPrivate::StateChanged(MediaPlayer::State state) {
    if (onStateChanged) {
        onStateChanged(state);
    }

    if (d_bus && player_slot) {
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "PlaybackStatus", NULL);
    }
}

void MediaPlayerPrivate::PlaybackStatusChanged(MediaPlayer::State state) {
    control_only_mediaplayer_state = state;

    if (d_bus && player_slot) {
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "PlaybackStatus", NULL);
    }
}

void MediaPlayerPrivate::ControlOnlyStateChanged(MediaPlayer::State state) {
    if (onStateChanged) {
        onStateChanged(state);
    }
}

gboolean MediaPlayerPrivate::BusCallback(GstBus *bus G_GNUC_UNUSED, GstMessage *msg, gpointer data) {
    auto priv = (MediaPlayerPrivate *)data;

    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_ERROR: {
            gchar *debug;
            GError *error;

            gst_message_parse_error(msg, &error, &debug);

            if (priv->onError)
                priv->onError(MediaPlayer::ErrorType::GENERAL, error->message, debug);

            g_error_free(error);
            g_free(debug);

            break;
        }

        case GST_MESSAGE_ASYNC_DONE: {
            if (priv->onAsyncDone) {
                if (priv->skip_async) {
                    priv->skip_async = false;
                } else {
                    priv->onAsyncDone();
                }
            }
            break;
        }

        case GST_MESSAGE_EOS: {
            if (priv->onEndOfStream)
                priv->onEndOfStream();

            /// Note: Releasing wake lock after EOS.
            /// Cases of playlist, loop and shuffle mode should be handled from within the App
            if (priv->is_wake_lock_) {
                priv->is_wake_lock_ = false;
                priv->SystemWakeLockToggle(priv->is_wake_lock_);
            }
            break;
        }

        case GST_MESSAGE_STATE_CHANGED: {
            if (GST_MESSAGE_SRC(msg) == GST_OBJECT(priv->pipeline)) {
                GstState new_state, pending_state, old_state;
                gst_message_parse_state_changed(msg, &old_state, &new_state, &pending_state);

                /// Aquire the wake lock.
                if ((pending_state == GST_STATE_PLAYING || new_state == GST_STATE_PLAYING) && (!priv->is_wake_lock_)) {
                    priv->is_wake_lock_ = true;
                    priv->SystemWakeLockToggle(priv->is_wake_lock_);
                }

                /// Release the wake lock.
                if ((old_state == GST_STATE_PLAYING) && (priv->is_wake_lock_)) {
                    priv->is_wake_lock_ = false;
                    priv->SystemWakeLockToggle(priv->is_wake_lock_);
                }

                if (new_state == GST_STATE_PAUSED && pending_state == GST_STATE_PLAYING) {
                    auto start = priv->seek_offset.count();
                    if (start) {
                        if (gst_element_seek(GST_ELEMENT(priv->pipeline), 1.0, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH,
                                GST_SEEK_TYPE_SET, start, GST_SEEK_TYPE_NONE, GST_CLOCK_TIME_NONE)) {
                            priv->skip_async = true;
                        }

                        priv->seek_offset = std::chrono::nanoseconds(0);
                    }
                }

                if (pending_state == GST_STATE_VOID_PENDING) {
                    switch (new_state) {
                        case GST_STATE_PLAYING:
                            priv->StateChanged(MediaPlayer::State::Playing);
                            break;

                        case GST_STATE_PAUSED:
                            priv->StateChanged(MediaPlayer::State::Paused);
                            break;

                        case GST_STATE_NULL:

                        case GST_STATE_READY:

                        default:
                            // We don't handle these here
                            break;
                    }
                }
            }
            break;
        }

        case GST_MESSAGE_TAG: {
            GstTagList *tags = NULL;
            gst_message_parse_tag(msg, &tags);
            gst_tag_list_foreach(tags, MediaPlayerPrivate::FillMetadata, priv);
            priv->MetadataChanged();
            gst_tag_list_unref(tags);
            break;
        }

        case GST_MESSAGE_BUFFERING: {
            gint buffering_percent = 0;
            gst_message_parse_buffering(msg, &buffering_percent);
            if (priv->onBuffering)
                priv->onBuffering(buffering_percent);
            break;
        }

        case GST_MESSAGE_REQUEST_STATE: {
            GstState state;
            gst_message_parse_request_state(msg, &state);
            gst_element_set_state(GST_ELEMENT(priv->pipeline), state);
            break;
        }

        default:
            break;
    }

    return TRUE;
}

gboolean MediaPlayerPrivate::MainloopIsRunning(MediaPlayerPrivate *priv) {
    // Wake up Create() now that the mainloop is running
    priv->thread_running = true;
    priv->cond.notify_one();

    return FALSE;
}

gboolean MediaPlayerPrivate::ProcessDBusRequest(gint fd G_GNUC_UNUSED, GIOCondition cond G_GNUC_UNUSED, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    // Process requests
    int r = sd_bus_process(priv->d_bus, NULL);

    if (r < 0 && priv->onError) {
        priv->onError(MediaPlayer::ErrorType::GENERAL, strerror(-r), {});
    }

    return TRUE;
}

void MediaPlayerPrivate::MainloopThread(MediaPlayerPrivate *priv) {
    g_main_context_push_thread_default(priv->thread_main_context);

    auto *idle_source = g_idle_source_new();
    g_source_set_callback(idle_source, (GSourceFunc)MediaPlayerPrivate::MainloopIsRunning, priv, NULL);
    g_source_attach(idle_source, priv->thread_main_context);

    if (priv->stream_type != MediaPlayer::StreamType::ControlOnly) {
        auto *bus = gst_pipeline_get_bus(priv->pipeline);
        gst_bus_add_watch(bus, MediaPlayerPrivate::BusCallback, priv);
        gst_object_unref(bus);
    }

    g_main_loop_run(priv->main_loop);

    g_source_destroy(idle_source);
    g_main_context_pop_thread_default(priv->thread_main_context);
    g_source_unref(idle_source);
}

const char *MediaPlayerPrivate::EnumToString(MediaPlayer::StreamType type) {
    switch (type) {
        case MediaPlayer::StreamType::Music:
            return "music";
        case MediaPlayer::StreamType::Cue:
            return "cue";
        case MediaPlayer::StreamType::Tone:
            return "tone";
        case MediaPlayer::StreamType::Alarm:
            return "alarm";
        case MediaPlayer::StreamType::VoiceUI:
            return "voiceui";
        case MediaPlayer::StreamType::Call:
            return "call";
        default:
            return "unknown";
    }
}

MediaPlayer::Result MediaPlayerPrivate::GstToMediaPlayerResult(GstStateChangeReturn ret) {
    auto res = MediaPlayer::Result::Failure;

    switch (ret) {
        case GST_STATE_CHANGE_SUCCESS:
            res = MediaPlayer::Result::Success;
            break;

        case GST_STATE_CHANGE_ASYNC:
            res = MediaPlayer::Result::Async;
            break;

        case GST_STATE_CHANGE_FAILURE:
            res = MediaPlayer::Result::Failure;
            break;

        case GST_STATE_CHANGE_NO_PREROLL:
            res = MediaPlayer::Result::Async;
            break;
    }

    return res;
}

bool MediaPlayerPrivate::GstFlowReturnToBool(GstFlowReturn ret) {
    auto res = false;

    switch (ret) {
        case GST_FLOW_CUSTOM_SUCCESS_2:
        case GST_FLOW_CUSTOM_SUCCESS_1:
        case GST_FLOW_CUSTOM_SUCCESS:
        case GST_FLOW_OK:
            res = true;
            break;

        case GST_FLOW_ERROR:
        case GST_FLOW_NOT_SUPPORTED:
        default:
            res = false;
            break;
    }

    return res;
}

void MediaPlayerPrivate::FillMetadata(const GstTagList *list, const gchar *tag, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    int num = gst_tag_list_get_tag_size(list, tag);

    for (int i = 0; i < num; i++) {
        const GValue *val;
        GstSample *sample;
        GstBuffer *buf;
        GstMapInfo map;

        val = gst_tag_list_get_value_index(list, tag, i);

        if ((strcmp(tag, "album") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata[MediaPlayer::Tag::Album] = g_value_get_string(val);

        if ((strcmp(tag, "artist") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata[MediaPlayer::Tag::Artist] = g_value_get_string(val);

        if ((strcmp(tag, "bitrate") == 0) && G_VALUE_HOLDS_UINT(val)) {
            guint bitrate = g_value_get_uint(val);
            priv->metadata[MediaPlayer::Tag::AudioBitrate] = std::to_string(bitrate);
        }

        if ((strcmp(tag, "genre") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata[MediaPlayer::Tag::Genre] = g_value_get_string(val);

        if ((strcmp(tag, "title") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata[MediaPlayer::Tag::Title] = g_value_get_string(val);

        if ((strcmp(tag, "location") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata[MediaPlayer::Tag::Url] = g_value_get_string(val);

        if ((strcmp(tag, "image") == 0) && GST_VALUE_HOLDS_SAMPLE(val)) {
            sample = gst_value_get_sample(val);
            buf = gst_sample_get_buffer(sample);
            gst_buffer_map(buf, &map, GST_MAP_READ);

            GstCaps *caps = gst_sample_get_caps(sample);

            std::string str = gst_structure_get_name(gst_caps_get_structure(caps, 0));
            // Here expectation is that data in GstSample is always of type "image/xx"
            std::string format = str.substr(str.find("/") + 1);

            if (!format.empty()) {
                std::ofstream file(TMP_PATH "/cover_art_" + priv->app_name + "." + format, std::ofstream::out);
                file.write((char *)map.data, map.size);

                priv->local_cover_art = true;
            }

            gst_buffer_unmap(buf, &map);

            priv->metadata[MediaPlayer::Tag::CoverArt] = TMP_PATH "/cover_art_" + priv->app_name + "." + format;
        }
    }
}

void MediaPlayerPrivate::ClearMetadata() {
    if (local_cover_art == true) {
        //Delete Cover Art only if it's generated by MediaPlayer Library.
        std::remove(metadata[MediaPlayer::Tag::CoverArt].c_str());
        local_cover_art = false;
    }

    if (!metadata.empty())
        metadata.clear();
}

int MediaPlayerPrivate::InitMuteCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *e;
    int r;

    e = sd_bus_message_get_error(m);
    if (e) {
        if (priv->onError)
            priv->onError(MediaPlayer::ErrorType::IPC, e->message, {});

        return -1;
    }

    do {
        r = sd_bus_message_enter_container(m, 'v', "b");
        if (r < 0) {
            break;
        }

        r = sd_bus_message_read_basic(m, 'b', &priv->mute_state);
        if (r < 0) {
            break;
        }

        r = sd_bus_message_exit_container(m);
        if (r < 0) {
            break;
        }
    } while (false);

    return 1;
}

int MediaPlayerPrivate::InitVolumeCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *e;
    double volume = 1.0;
    int r;

    e = sd_bus_message_get_error(m);
    if (e) {
        if (priv->onError)
            priv->onError(MediaPlayer::ErrorType::IPC, e->message, {});

        return -1;
    }

    do {
        r = sd_bus_message_enter_container(m, 'v', "d");
        if (r < 0) {
            break;
        }

        r = sd_bus_message_read_basic(m, 'd', &volume);
        if (r < 0) {
            break;
        }

        r = sd_bus_message_exit_container(m);
        if (r < 0) {
            break;
        }
    } while (false);

    /** Checks if value returned by dbus method call is
     * within boundaries i.e. (0-1). */
    priv->volume = (volume < 0.0) ? 0.0 : (volume > 1.0) ? 1.0 : volume;

    return 1;
}

void MediaPlayerPrivate::InitialiseMuteStatus() {
    int r;

    if (d_bus) {
        r = sd_bus_call_method_async(d_bus, NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Get",
            MediaPlayerPrivate::InitMuteCb,
            this,
            "ss",
            "com.qualcomm.qti.adk.audiomanager.global_controller",
            "Mute");

        if (r < 0) {
            return;
        }
    }

    return;
}

void MediaPlayerPrivate::InitialiseVolumeStatus() {
    int r;

    if (d_bus) {
        r = sd_bus_call_method_async(d_bus, NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Get",
            MediaPlayerPrivate::InitVolumeCb,
            this,
            "ss",
            "com.qualcomm.qti.adk.audiomanager.global_controller",
            "Volume");

        if (r < 0) {
            return;
        }
    }

    return;
}

int MediaPlayerPrivate::PropertiesChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const char *object;
    int r = sd_bus_message_read_basic(m, 's', &object);

    if (strcmp(object, "com.qualcomm.qti.adk.audiomanager.global_controller") == 0) {
        const char *contents = NULL;
        char type;
        r = sd_bus_message_peek_type(m, &type, &contents);

        if (SD_BUS_TYPE_ARRAY == type) {
            r = sd_bus_message_enter_container(m, type, contents);
            if (r < 0) {
                return r;
            }
            for (;;) {
                r = sd_bus_message_peek_type(m, &type, &contents);
                if (r < 0)
                    break;
                r = sd_bus_message_enter_container(m, type, contents);
                if (r < 0)
                    break;
                {
                    r = sd_bus_message_read_basic(m, 's', &contents);
                    if (r == 0 || r < 0)
                        break;

                    std::string name(contents);

                    if (name.compare("Mute") == 0) {
                        int value;
                        r = sd_bus_message_peek_type(
                            m, &type, &contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_enter_container(m, type, contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_read_basic(m, 'b', &value);
                        if (r < 0)
                            break;

                        priv->mute_state = value ? true : false;

                        if (priv->onMuteUpdated)
                            priv->onMuteUpdated(priv->mute_state);

                        r = sd_bus_message_exit_container(m);
                    }

                    if (name.compare("Volume") == 0) {
                        double value;
                        r = sd_bus_message_peek_type(
                            m, &type, &contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_enter_container(m, type, contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_read_basic(m, 'd', &value);
                        if (r < 0)
                            break;

                        priv->volume = value;

                        if (priv->onVolumeUpdated)
                            priv->onVolumeUpdated(priv->volume);

                        r = sd_bus_message_exit_container(m);
                    }

                    /// Skip Processing of the rest of the containers data of variant type
                    r = sd_bus_message_skip(m, "v");
                }
                r = sd_bus_message_exit_container(m);
            }
            r = sd_bus_message_exit_container(m);
            if (r < 0)
                return r;
        }
    }

    return 1;
}

int MediaPlayerPrivate::DBusInit() {
    int res;
    std::string rule("type='signal',sender='com.qualcomm.qti.adk.audiomanager',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'");

    do {
        // Connect to the user bus this time
        res = sd_bus_open_user(&d_bus);

        if (res < 0) {
            break;
        }

        /// Take a well-known service name so that clients can find us
        if ((stream_type == MediaPlayer::StreamType::Music) || (stream_type == MediaPlayer::StreamType::ControlOnly)) {
            res = sd_bus_request_name(d_bus, ("org.mpris.MediaPlayer2." + app_name).c_str(), 0);

            if (res < 0) {
                break;
            }
        }

        /// Add a match for properties changed for Volume and Mute property.
        res = sd_bus_add_match(d_bus, &vm_match_slot, rule.c_str(), MediaPlayerPrivate::PropertiesChangedCb, this);

        if (res < 0) {
            break;
        }

        source = g_unix_fd_source_new(sd_bus_get_fd(d_bus), G_IO_IN);
        g_source_set_callback(source, (GSourceFunc)MediaPlayerPrivate::ProcessDBusRequest, this, NULL);
        g_source_attach(source, thread_main_context);
    } while (false);

    if (res < 0) {
        if (d_bus) {
            sd_bus_unref(d_bus);
            d_bus = NULL;
        }

        if (vm_match_slot) {
            sd_bus_slot_unref(vm_match_slot);
            vm_match_slot = NULL;
        }
    }

    return res;
}

void MediaPlayerPrivate::InitGlobalSetting() {
    /// Gets the initial value of Mute status.
    InitialiseMuteStatus();

    /// Gets the initial value of Volume.
    InitialiseVolumeStatus();

    return;
}

void MediaPlayerPrivate::NeedDataCb(GstAppSrc *src G_GNUC_UNUSED, guint size, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;

    if (priv->needData)
        priv->needData(size);
}

void MediaPlayerPrivate::EnoughDataCb(GstAppSrc *src G_GNUC_UNUSED, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;

    if (priv->enoughData)
        priv->enoughData();
}

gboolean MediaPlayerPrivate::SeekDataCb(GstAppSrc *src G_GNUC_UNUSED, guint64 offset, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;

    if (priv->seekData) {
        priv->seekData(offset);
        return TRUE;
    }

    return FALSE;
}

void MediaPlayerPrivate::SourceSetup(GstElement *pipeline G_GNUC_UNUSED, GstElement *source, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    GstAppSrcCallbacks appSrcCbs;

    if (!priv->set_source_buffer_)
        return;

    /* Configure appsrc with caps */
    if (priv->appsrc)
        gst_object_unref(priv->appsrc);
    priv->appsrc = GST_APP_SRC(gst_object_ref(source));

    if (priv->caps) {
        gst_app_src_set_caps(priv->appsrc, priv->caps);
        gst_caps_unref(priv->caps);
    }

    /* Set up Callbacks */
    appSrcCbs.need_data = NeedDataCb;
    if (priv->seekData) {
        appSrcCbs.seek_data = SeekDataCb;
        g_object_set(G_OBJECT(priv->appsrc), "stream-type", GST_APP_STREAM_TYPE_SEEKABLE, NULL);
    }
    if (priv->enoughData) {
        appSrcCbs.enough_data = EnoughDataCb;
    }

    if (priv->is_raw_format_)
        g_object_set(G_OBJECT(priv->appsrc), "format", GST_FORMAT_TIME, NULL);
    else
        g_object_set(G_OBJECT(priv->appsrc), "format", GST_FORMAT_BYTES, NULL);

    gst_app_src_set_callbacks(priv->appsrc, &appSrcCbs, priv, NULL);
}

void MediaPlayerPrivate::DBusDeinit() {
    if (slot) {
        sd_bus_slot_unref(slot);
        slot = NULL;
    }

    if (player_slot) {
        sd_bus_slot_unref(player_slot);
        player_slot = NULL;
    }

    if (vm_match_slot) {
        sd_bus_slot_unref(vm_match_slot);
        vm_match_slot = NULL;
    }

    if (d_bus) {
        sd_bus_flush_close_unref(d_bus);
        d_bus = NULL;
    }
}

int MediaPlayerPrivate::MethodHandlerCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    const sd_bus_error *e;
    auto priv = (MediaPlayerPrivate *)userdata;

    e = sd_bus_message_get_error(m);
    if (e) {
        if (priv->onError)
            priv->onError(MediaPlayer::ErrorType::IPC, e->message, {});

        return -1;
    }
    return 1;
}

bool MediaPlayerPrivate::CanLoop() {
    if (onLoopModeChange)
        return true;
    else
        return false;
}

bool MediaPlayerPrivate::CanShuffle() {
    if (onShuffleStatusChange)
        return true;
    else
        return false;
}

bool MediaPlayerPrivate::CanGoNext() {
    if (onNext)
        return true;
    else
        return false;
}

bool MediaPlayerPrivate::CanGoPrevious() {
    if (onPrevious)
        return true;
    else
        return false;
}

MediaPlayer::StreamType MediaPlayerPrivate::GetStreamType() {
    return stream_type;
}

bool MediaPlayerPrivate::PlayCb() {
    if (onPlay) {
        onPlay();
        return true;
    }

    return false;
}

bool MediaPlayerPrivate::PauseCb() {
    if (onPause) {
        onPause();
        return true;
    }

    return false;
}

bool MediaPlayerPrivate::StopCb() {
    if (onStop) {
        onStop();
        return true;
    }

    return false;
}

bool MediaPlayerPrivate::Init(std::string name, MediaPlayer::StreamType type, MediaPlayer::Flags flags, MediaPlayer::Properties props) {
    // Read value of compressed offload flag from database.
    if (config_)
        config_->Read(&compressed_offload_flag, "mediaplayer.compressed_offload");

    if (type != MediaPlayer::StreamType::ControlOnly) {
        // Technically this needs to be called just once, but repeated calls will
        // have no effect
        if (!gst_init_check(0, NULL, NULL))
            return false;

        // Creating pipeline with playbin
        pipeline = GST_PIPELINE(gst_element_factory_make("playbin", "player"));

        if (flags & MediaPlayer::Flags::EnableBuffering) {
            gint playbin_flags;

            g_object_get(pipeline, "flags", &playbin_flags, NULL);
            // Set GST_PLAY_FLAG_BUFFERING
            g_object_set(pipeline, "flags", playbin_flags | (1 << 8), NULL);
        }

        g_signal_connect(pipeline, "source-setup", G_CALLBACK(MediaPlayerPrivate::SourceSetup), this);

        g_signal_connect(pipeline, "element-setup", G_CALLBACK(MediaPlayerPrivate::ElementSetupCb), this);

        if ((flags & MediaPlayer::Flags::Timestamp) && compressed_offload_flag) {
            // Use pulsedirectsink, which supports timestamping
            pulse_sink = gst_element_factory_make("pulsedirectsink", "audiosink");
            g_object_set(pulse_sink, "provide-clock", FALSE, NULL);
            // Because of limitations in pulsedirectsink we can't set
            // the buffer in ms, so for now, assume multichannel
            // playback (most common case for timestamped rendering),
            // i.e. 12 channels, 16bits, 48KHz.
            // Set tlength to 100ms to buffer as much as possible near
            // the sinks (ideally should be max of playback latency so
            // that most of the audio is buffered in PulseAudio instead
            // of GStreamer)
            g_object_set(pulse_sink, "tlength", 12 * 2 * 48000 * 100 / 1000, NULL);
            // Set minreq to 5ms (size of a HDMI packet is currently 5.3ms)
            g_object_set(pulse_sink, "minreq", 12 * 2 * 48000 * 5 / 1000, NULL);
            // Set prebuf 50ms (balance between having enough data to
            // fill the sinks despite needing to skip some late chunks,
            // and delaying the playback start to have enough buffer)
            g_object_set(pulse_sink, "prebuf", 12 * 2 * 48000 * 50 / 1000, NULL);
            g_object_set(pulse_sink, "timestamp", TRUE, NULL);
        } else if (compressed_offload_flag && (type == MediaPlayer::StreamType::Music)) {
            pulse_sink = gst_element_factory_make("pulsedirectsink", "audiosink");
            g_object_set(pulse_sink, "provide-clock", FALSE, NULL);
            g_object_set(pulse_sink, "device", "offload0", NULL);
        } else {
            // Use standard pulsesink for other cases
            pulse_sink = gst_element_factory_make("pulsesink", "audiosink");
            if (compressed_offload_flag)
                g_object_set(pulse_sink, "device", "offload1", NULL);
        }

        auto *st = gst_structure_new("property",
            "media.role", G_TYPE_STRING, EnumToString(type),
            "qti.adk.mediaplayerlib.name", G_TYPE_STRING, name.c_str(),
            NULL);

        for (auto prop : props) {
            gst_structure_set(st, prop.first.c_str(), G_TYPE_STRING, prop.second.c_str(), NULL);
        }

        g_object_set(pulse_sink, "stream-properties", st, NULL);
        gst_structure_free(st);

        g_object_set(pipeline, "audio-sink", pulse_sink, NULL);
    }

    stream_type = type;
    app_name = name;

    thread_main_context = g_main_context_new();
    main_loop = g_main_loop_new(thread_main_context, FALSE);

    std::unique_lock<std::mutex> lock(mutex);

    // Start up a thread for receiving callbacks from the pipeline's bus
    thread_running = false;
    thread = std::thread(MediaPlayerPrivate::MainloopThread, this);

    // Wait until the thread is actually created
    cond.wait(lock, [this] { return thread_running; });

    if (DBusInit() < 0)
        return false;

    if ((stream_type == MediaPlayer::StreamType::Music) || (stream_type == MediaPlayer::StreamType::ControlOnly)) {
        MPRISInit();
    }

    InitGlobalSetting();

    if (stream_type == MediaPlayer::StreamType::ControlOnly)
        return true;
    else {
        if (pipeline)
            return true;
        else
            return false;
    }
}

bool MediaPlayerPrivate::SetSource(std::string uri) {
    if (set_source_buffer_) {
        return false;
    }

    if (!gst_uri_is_valid(uri.c_str()))
        return false;

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_READY);

    if (ret == GST_STATE_CHANGE_SUCCESS) {
        g_object_set(pipeline, "uri", uri.c_str(), NULL);
        ClearMetadata();
        return true;
    }

    return false;
}

bool MediaPlayerPrivate::SetSource(MediaPlayer::MediaInfo info, std::function<void(size_t size)> needDataCb, std::function<void(uint64_t offset)> seekDataCb, std::function<void(void)> enoughDataCb) {
    if (!info.format.empty()) {
        caps = gst_caps_from_string(info.format.c_str());
        is_raw_format_ = true;
        if (!caps)
            return false;
    }

    set_source_buffer_ = true;
    needData = needDataCb;
    enoughData = enoughDataCb;
    seekData = seekDataCb;

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_READY);
    if (ret != GST_STATE_CHANGE_SUCCESS)
        return false;

    ClearMetadata();

    /* set appsrc to playbin */
    g_object_set(pipeline, "uri", "appsrc://", NULL);

    return true;
}

bool MediaPlayerPrivate::SetSource(std::function<void(size_t size)> needDataCb, std::function<void(uint64_t size)> seekDataCb, std::function<void(void)> enoughDataCb) {
    MediaPlayer::MediaInfo unknown_media_format;
    unknown_media_format.format.clear();

    is_raw_format_ = false;
    return SetSource(unknown_media_format, needDataCb, seekDataCb, enoughDataCb);
}

bool MediaPlayerPrivate::PushBuffer(void *data, size_t size) {
    auto gst_buffer = gst_buffer_new_and_alloc(size);
    gst_buffer_fill(gst_buffer, 0, data, size);

    auto ret = gst_app_src_push_buffer(GST_APP_SRC(appsrc), gst_buffer);

    return GstFlowReturnToBool(ret);
}
bool MediaPlayerPrivate::PushBuffer(void *data, size_t size, std::chrono::nanoseconds duration, std::chrono::nanoseconds timestamp) {
    auto gst_buffer = gst_buffer_new_and_alloc(size);
    gst_buffer_fill(gst_buffer, 0, data, size);

    auto dur = duration.count();
    auto ts = timestamp.count();

    GST_BUFFER_PTS(gst_buffer) = ts;
    GST_BUFFER_DURATION(gst_buffer) = dur;

    auto ret = gst_app_src_push_buffer(GST_APP_SRC(appsrc), gst_buffer);

    return GstFlowReturnToBool(ret);
}

bool MediaPlayerPrivate::PushEndOfStream() {
    auto ret = gst_app_src_end_of_stream(GST_APP_SRC(appsrc));

    return GstFlowReturnToBool(ret);
}

size_t MediaPlayerPrivate::GetBufferLevel() {
    if (!appsrc)
        return 0;
    else
        return gst_app_src_get_current_level_bytes(appsrc);
}

bool MediaPlayerPrivate::Next() {
    if (onNext) {
        onNext();
        return true;
    }

    return false;
}

bool MediaPlayerPrivate::Previous() {
    if (onPrevious) {
        onPrevious();
        return true;
    }

    return false;
}

MediaPlayer::LoopMode MediaPlayerPrivate::GetLoopMode() {
    return loop_mode_;
}

void MediaPlayerPrivate::SetLoopMode(MediaPlayer::LoopMode mode) {
    if (onLoopModeChange && (loop_mode_ != mode)) {
        loop_mode_ = mode;

        onLoopModeChange(mode);

        if (d_bus && player_slot) {
            sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
                "org.mpris.MediaPlayer2.Player", "LoopStatus", NULL);
        }
    }
}

bool MediaPlayerPrivate::GetShuffleStatus() {
    return shuffle_status_;
}

void MediaPlayerPrivate::SetShuffleStatus(bool status) {
    if (onShuffleStatusChange && (shuffle_status_ != status)) {
        shuffle_status_ = status;

        onShuffleStatusChange(status);

        if (d_bus && player_slot) {
            sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
                "org.mpris.MediaPlayer2.Player", "Shuffle", NULL);
        }
    }
}

MediaPlayer::Result MediaPlayerPrivate::Play() {
    if (stream_type == MediaPlayer::StreamType::ControlOnly) {
        PlaybackStatusChanged(MediaPlayer::State::Playing);
        return MediaPlayer::Result::Success;
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_PLAYING);
    auto res = GstToMediaPlayerResult(ret);

    return res;
}

MediaPlayer::Result MediaPlayerPrivate::Pause() {
    if (stream_type == MediaPlayer::StreamType::ControlOnly) {
        PlaybackStatusChanged(MediaPlayer::State::Paused);
        return MediaPlayer::Result::Success;
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_PAUSED);
    auto res = GstToMediaPlayerResult(ret);

    return res;
}

MediaPlayer::Result MediaPlayerPrivate::Stop() {
    if (stream_type == MediaPlayer::StreamType::ControlOnly) {
        PlaybackStatusChanged(MediaPlayer::State::Stopped);
        return MediaPlayer::Result::Success;
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_NULL);

    StateChanged(MediaPlayer::State::Stopped);
    ClearMetadata();

    auto res = GstToMediaPlayerResult(ret);

    return res;
}

void MediaPlayerPrivate::SetRateRequest(double rate) {
    if (onRateChangeRequest && (std::abs(rate_ - rate) > 0.001)) {
        onRateChangeRequest(rate);
    }
}

void MediaPlayerPrivate::SetSupportedRateRange(double min, double max) {
    min_rate_ = ((min == 0) || (min >= 1.0)) ? 1.0 : min;
    max_rate_ = (std::abs(max - 1.0) > 0.001) ? max : 1.0;

    if (d_bus && player_slot) {
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "MinimumRate", NULL);
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "MaximumRate", NULL);
    }
}

double MediaPlayerPrivate::GetPlaybackRate() {
    return rate_;
}

double MediaPlayerPrivate::GetMinPlaybackRate() {
    return min_rate_;
}

double MediaPlayerPrivate::GetMaxPlaybackRate() {
    return max_rate_;
}

bool MediaPlayerPrivate::SetRate(double rate) {
    if (stream_type == MediaPlayer::StreamType::ControlOnly || set_source_buffer_) {
        rate_ = rate;
    } else {
        // TODO: Set the rate on pipeline based on the rate provide if the type is URI
        rate_ = rate;
    }

    if (d_bus && player_slot) {
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "Rate", NULL);
    }
    return true;
}

bool MediaPlayerPrivate::SetRate(double rate, std::chrono::seconds position) {
    // TODO: Check if the type is application source buffer, valid position value and set the rate on the pipeline
    return true;
}

bool MediaPlayerPrivate::SetRate(double rate, uint64_t offset) {
    // TODO: Check if the type is application source buffer, valid offset value and set the rate on the pipeline
    return true;
}

std::chrono::nanoseconds MediaPlayerPrivate::GetDuration() {
    gint64 duration;

    if (gst_element_query_duration(GST_ELEMENT(pipeline), GST_FORMAT_TIME, &duration)) {
        return std::chrono::nanoseconds(duration);
    } else {
        return std::chrono::nanoseconds(0);
    }
}

std::chrono::nanoseconds MediaPlayerPrivate::GetPosition() {
    gint64 position;

    if ((std::get<0>(GetCurrentState()) == MediaPlayer::State::Paused) || (std::get<0>(GetCurrentState()) == MediaPlayer::State::Playing)) {
        if (gst_element_query_position(GST_ELEMENT(pipeline), GST_FORMAT_TIME, &position)) {
            return std::chrono::nanoseconds(position);
        }
    }

    return std::chrono::nanoseconds(0);
}

bool MediaPlayerPrivate::IsSeekable() {
    GstQuery *query;
    gint64 start, end;
    gboolean seekable = false;

    if (is_raw_format_)
        query = gst_query_new_seeking(GST_FORMAT_TIME);
    else
        query = gst_query_new_seeking(GST_FORMAT_BYTES);

    if (gst_element_query(GST_ELEMENT(pipeline), query)) {
        gst_query_parse_seeking(query, NULL, &seekable, &start, &end);
        gst_query_unref(query);
    }
    return seekable;
}

MediaPlayer::Result MediaPlayerPrivate::Seek(std::chrono::nanoseconds position) {
    auto start = position.count();
    GstState current_state;

    gst_element_get_state(GST_ELEMENT(pipeline), &current_state, NULL, GST_CLOCK_TIME_NONE);
    if (current_state == GST_STATE_READY || current_state == GST_STATE_NULL) {
        seek_offset = position;

        if (d_bus && player_slot) {
            sd_bus_emit_signal(d_bus, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "Seeked", "x", position / 1000);
        }
        return MediaPlayer::Result::Success;
    }

    /* for unknown format seek the duration may be -1 check for is_seekable */
    if (position <= GetDuration() || IsSeekable()) {
        if (gst_element_seek(GST_ELEMENT(pipeline), 1.0, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH, GST_SEEK_TYPE_SET,
                start, GST_SEEK_TYPE_NONE, GST_CLOCK_TIME_NONE)) {
            if (d_bus && player_slot) {
                sd_bus_emit_signal(d_bus, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "Seeked", "x", position / 1000);
            }
            return MediaPlayer::Result::Success;
        }
    }

    return MediaPlayer::Result::Failure;
}

MediaPlayer::State MediaPlayerPrivate::GetState() {
    if (stream_type == MediaPlayer::StreamType::ControlOnly)
        return control_only_mediaplayer_state;

    GstState current_state;
    gst_element_get_state(GST_ELEMENT(pipeline), &current_state, NULL, GST_CLOCK_TIME_NONE);

    return StateToEnum(current_state);
}

std::tuple<MediaPlayer::State, MediaPlayer::Result> MediaPlayerPrivate::GetCurrentState() {
    std::tuple<MediaPlayer::State, MediaPlayer::Result> res;

    if (stream_type == MediaPlayer::StreamType::ControlOnly) {
        res = std::make_tuple(control_only_mediaplayer_state, MediaPlayer::Result::Success);
        return res;
    }

    GstState current_state;
    auto ret = gst_element_get_state(GST_ELEMENT(pipeline), &current_state, NULL, 0);

    res = std::make_tuple(StateToEnum(current_state), GstToMediaPlayerResult(ret));

    return res;
}

std::map<MediaPlayer::Tag, std::string> MediaPlayerPrivate::GetMetadata() {
    if (stream_type == MediaPlayer::StreamType::ControlOnly)
        return metadata;

    metadata[MediaPlayer::Tag::Duration] = std::to_string(GetDuration().count());

    if (pulse_sink) {
        GstPad *sink_pad = gst_element_get_static_pad(pulse_sink, "sink");
        GstCaps *sink_caps = gst_pad_get_current_caps(sink_pad);

        const GValue *val = gst_structure_get_value(gst_caps_get_structure(sink_caps, 0), "format");
        if (G_VALUE_HOLDS_STRING(val)) {
            metadata[MediaPlayer::Tag::SampleFormat] = g_value_get_string(val);
        }

        val = gst_structure_get_value(gst_caps_get_structure(sink_caps, 0), "channels");
        if (G_VALUE_HOLDS_INT(val)) {
            metadata[MediaPlayer::Tag::Channels] = std::to_string(g_value_get_int(val));
        }

        val = gst_structure_get_value(gst_caps_get_structure(sink_caps, 0), "rate");
        if (G_VALUE_HOLDS_INT(val)) {
            metadata[MediaPlayer::Tag::SampleRate] = std::to_string(g_value_get_int(val));
        }

        gst_object_unref(GST_OBJECT(sink_pad));
        gst_caps_unref(sink_caps);
    }

    return metadata;
}

void MediaPlayerPrivate::SetMetadata(std::map<MediaPlayer::Tag, std::string> m) {
    ClearMetadata();

    metadata = m;

    MetadataChanged();

    return;
}

bool MediaPlayerPrivate::GetMute() {
    return mute_state;
}

bool MediaPlayerPrivate::SetMute(bool value) {
    int ret = 0;

    if (d_bus) {
        ret = sd_bus_call_method_async(d_bus,
            NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Set",
            MediaPlayerPrivate::MethodHandlerCb,
            this,
            "ssv",
            "com.qualcomm.qti.adk.audiomanager.global_controller",
            "Mute",
            "b",
            value);
    }

    if (ret < 0) {
        return false;
    }

    return true;
}

double MediaPlayerPrivate::GetVolume() {
    return volume;
}

bool MediaPlayerPrivate::SetVolume(double value) {
    int ret = 0;

    /** Checks if value is within boundaries i.e. (0-1). */
    value = (value < 0.0) ? 0.0 : (value > 1.0) ? 1.0 : value;

    if (d_bus) {
        ret = sd_bus_call_method_async(d_bus, NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Set",
            MediaPlayerPrivate::MethodHandlerCb,
            this,
            "ssv",
            "com.qualcomm.qti.adk.audiomanager.global_controller",
            "Volume",
            "d",
            value);
    }

    if (ret < 0) {
        return false;
    }

    return true;
}

void MediaPlayerPrivate::SetOnErrorCb(std::function<void(MediaPlayer::ErrorType error_type, std::string error_msg, std::string debug_msg)> onErrorCb) {
    onError = onErrorCb;
}

void MediaPlayerPrivate::SetOnAsyncDoneCb(std::function<void(void)> onAsyncDoneCb) {
    onAsyncDone = onAsyncDoneCb;
}

void MediaPlayerPrivate::SetOnEndOfStreamCb(std::function<void(void)> onEndOfStreamCb) {
    onEndOfStream = onEndOfStreamCb;
}

void MediaPlayerPrivate::SetOnStateChangedCb(std::function<void(MediaPlayer::State new_state)> onStateChangedCb) {
    onStateChanged = onStateChangedCb;
}

void MediaPlayerPrivate::SetOnMetadataChangedCb(std::function<void(void)> onMetadataChangedCb) {
    onMetadataChanged = onMetadataChangedCb;
}

void MediaPlayerPrivate::SetNextCb(std::function<void(void)> onNextCb) {
    onNext = onNextCb;
}

void MediaPlayerPrivate::SetPreviousCb(std::function<void(void)> onPreviousCb) {
    onPrevious = onPreviousCb;
}

void MediaPlayerPrivate::SetLoopModeChangeCb(std::function<void(MediaPlayer::LoopMode status)> onLoopModeChangeCb) {
    onLoopModeChange = onLoopModeChangeCb;
}

void MediaPlayerPrivate::SetShuffleStatusChangeCb(std::function<void(bool)> onShuffleStatusChangeCb) {
    onShuffleStatusChange = onShuffleStatusChangeCb;
}

void MediaPlayerPrivate::SetBufferingCb(std::function<void(unsigned int buffering_percent)> onBufferingCb) {
    onBuffering = onBufferingCb;
}

void MediaPlayerPrivate::SetOnMuteUpdatedCb(std::function<void(bool mute_state)> onMuteUpdatedCb) {
    onMuteUpdated = onMuteUpdatedCb;
}

void MediaPlayerPrivate::SetOnVolumeUpdatedCb(std::function<void(double volume)> onVolumeUpdatedCb) {
    onVolumeUpdated = onVolumeUpdatedCb;
}

void MediaPlayerPrivate::SetPlayCb(std::function<void(void)> onPlayCb) {
    onPlay = onPlayCb;
}

void MediaPlayerPrivate::SetPauseCb(std::function<void(void)> onPauseCb) {
    onPause = onPauseCb;
}

void MediaPlayerPrivate::SetStopCb(std::function<void(void)> onStopCb) {
    onStop = onStopCb;
}

void MediaPlayerPrivate::SetOnRateChangeRequestCallback(std::function<void(double)> onRateChangeRequestCb) {
    onRateChangeRequest = onRateChangeRequestCb;
}

void MediaPlayerPrivate::ElementSetupCb(GstElement *pipeline G_GNUC_UNUSED, GstElement *element, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    gchar *name = NULL;
    GstElementFactory *factory = gst_element_get_factory(element);

    if (factory)
        name = gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory));

    if (name) {
        if (g_strcmp0(name, "decodebin") == 0) {
            g_signal_connect(element, "pad-added", G_CALLBACK(DecodebinPadAddedCb), priv);
        } else if (g_strcmp0(name, "audioresample") == 0) {
            if (priv->higher_sample_rate_flag)
                g_object_set(element, "resample-method", 4, "quality", 0, NULL);
        }
        if (g_strcmp0(name, "pulsesink") == 0) {
            if (priv->channel_count == 1) {
                // Set pulseaudio stream with PA_STREAM_NO_REMAP_CHANNELS
                // Don't remap channels by their name, instead map them simply by their index
                g_object_set(element, "stream-flags", 0x00000010, NULL);
            } else {
                // Set pulseaudio stream with PA_STREAM_NO_REMIX_CHANNELS to not
                // upmix or downmix them to related channels
                g_object_set(element, "stream-flags", 0x00000020, NULL);
            }
        }
    }
}

void MediaPlayerPrivate::DecodebinPadAddedCb(GstElement *element, GstPad *pad, gpointer user_data) {
    GstCaps *caps = NULL;
    auto priv = (MediaPlayerPrivate *)user_data;

    priv->SetHigherSampleRate(false);
    caps = gst_pad_get_current_caps(pad);

    if (caps) {
        const GstStructure *s = NULL;
        const GValue *val = NULL;
        int channels = 0;
        int rate = 0;

        s = gst_caps_get_structure(caps, 0);

        val = gst_structure_get_value(s, "channels");
        if (val) {
            channels = g_value_get_int(val);
            priv->channel_count = channels;
        }

        val = NULL;
        val = gst_structure_get_value(s, "rate");
        if (val) {
            rate = g_value_get_int(val);
            if (rate > MAXRATE)
                priv->SetHigherSampleRate(true);
        }
        gst_caps_unref(caps);
    }
}

void MediaPlayerPrivate::SetHigherSampleRate(bool flag) {
    higher_sample_rate_flag = flag;
}

}  // namespace adk
