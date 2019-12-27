/*
 * Copyright (c) 2018-2020, The Linux Foundation. All rights reserved.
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
#include <stdio.h>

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

    if (main_loop)
        g_main_loop_quit(main_loop);

    // Wait until the thread has actually shut down
    if (thread.joinable())
        thread.join();

    if (main_loop)
        g_main_loop_unref(main_loop);

    if (thread_main_context)
        g_main_context_unref(thread_main_context);

    DBusDeinit();

    if (source) {
        g_source_destroy(source);
        g_source_unref(source);
    }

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

    EmitPropertyChangeSignal("Metadata");
}

void MediaPlayerPrivate::StateChanged(MediaPlayer::State state) {
    if (onStateChanged) {
        onStateChanged(state);
    }

    EmitPropertyChangeSignal("PlaybackStatus");
}

void MediaPlayerPrivate::PlaybackStatusChanged(MediaPlayer::State state) {
    control_only_mediaplayer_state = state;

    EmitPropertyChangeSignal("PlaybackStatus");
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

        pipeline = GST_PIPELINE(gst_pipeline_new ("audio-player"));
        play_sink = gst_element_factory_make("playsink", "playsink");
#ifdef ENABLE_LIVE_SRC
        pulsesrc = gst_element_factory_make("pulsesrc", "pulsesrc");
        pulsedirectsrc = gst_element_factory_make("pulsedirectsrc", "pulsedirectsrc");
        g_object_set(G_OBJECT(pulsedirectsrc), "encoding-format", "dsd", NULL );
        caps_filter = gst_element_factory_make("capsfilter", "capsfilter");

        stream_detect = gst_element_factory_make("dolbystreamdetect", "iec61937parser");
        if ( stream_detect ) {
            is_stream_detect_plugin_available = TRUE;
        } else {
            GST_CAT_WARNING(GST_CAT_DEFAULT, "Iec61937parser is not found! IEC Streams will be dropped ");
            stream_detect = gst_element_factory_make("identity","iec61937parser_passthrough");
            is_stream_detect_plugin_available = FALSE;
        }
        pcm_stream_detect = gst_element_factory_make("pcmstreamdetect", "pcmdetector");
        if (!pcm_stream_detect) {
            GST_CAT_WARNING(GST_CAT_DEFAULT, "pcmdetector is not found! Adding identity element instead.");
            pcm_stream_detect = gst_element_factory_make("identity","pcmdetector_passthrough");
        }
        pulsedirectsink = gst_element_factory_make("pulsedirectsink", "pulsedirectsink");
#if 0
         g_object_set(G_OBJECT(app_ctx.pulsedirectsink), "tlength", 32768, "device", "offload0", NULL );

         app_ctx.avdec = gst_element_factory_make("avdec_dsd_msbf_planar", "avdec");
         g_assert(app_ctx.avdec);
         g_object_ref_sink(app_ctx.avdec);

         if (latency == LATENCY_LOW)
            g_object_set(G_OBJECT(app_ctx.pulsesrc), "stream-flags", 0x0000220f, "buffer-time", (gint64)40000, "latency-time", (gint64)10000, NULL );
         else
            g_object_set(G_OBJECT(app_ctx.pulsesrc), "stream-flags", 0x0000220f, "buffer-time", (gint64)600000, NULL );

#endif
        avdec_dsd = gst_element_factory_make("avdec_dsd_msbf_planar", "avdec"); 
        create_dolby_postproc_bin();
#else
        // Creating pipeline with uridecodebin
        uridecodebin = gst_element_factory_make("uridecodebin", "player");

        if (flags & MediaPlayer::Flags::EnableBuffering) {
            // Set GST_PLAY_FLAG_BUFFERING
            g_object_set(uridecodebin, "use-buffering", 1 << 8, NULL);
        }

        g_signal_connect(uridecodebin, "source-setup", G_CALLBACK(MediaPlayerPrivate::SourceSetup), this);

         /* TODO need equivalent handling in uridecodebin */
        //g_signal_connect(pipeline, "element-setup", G_CALLBACK(MediaPlayerPrivate::ElementSetupCb), this);
        g_signal_connect (uridecodebin, "pad-added", G_CALLBACK (MediaPlayerPrivate::UriDecodeBinPadAdded), this);

        gst_bin_add_many (GST_BIN (pipeline),uridecodebin,play_sink, NULL);
#endif

        //gst_element_link(uridecodebin, play_sink);
 
        if (flags & MediaPlayer::Flags::Timestamp) {
            // Use pulsedirectsink, which supports timestamping
            pulse_sink = gst_element_factory_make("pulsedirectsink", "audiosink");
            g_object_set(pulse_sink, "provide-clock", FALSE, NULL);
            // With timestamps rendering, we do not need to delay the playback
            // to ensure glitch free playback since the timestamps will do it
            // already. And we do not even want to delay sending the packets
            // either or the audio could arrive too late.
            // Similarly, there is no need for prebuffering (but we do want it
            // to be non-zero to allow auto-uncorking of the stream).
            // And minreq doesn't matter since we work with whole packets.
            g_object_set(pulse_sink, "timestamp", TRUE, "tlength", 1, "minreq", 1, "prebuf", 1, NULL);
        } else if (compressed_offload_flag && (type == MediaPlayer::StreamType::Music)) {
            pulse_sink = gst_element_factory_make("pulsedirectsink", "audiosink");
            g_object_set(pulse_sink, "provide-clock", FALSE, NULL);
            g_object_set(pulse_sink, "device", "offload0", NULL);
        } else {
            // Use standard pulsesink for other cases
            pulse_sink = gst_element_factory_make("pulsesink", "audiosink");
            if (compressed_offload_flag || type != MediaPlayer::StreamType::Music)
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

        g_object_set(play_sink, "audio-sink", pulse_sink, NULL);
    }

    stream_type = type;
    app_name = name;

    thread_main_context = g_main_context_new();
    main_loop = g_main_loop_new(thread_main_context, FALSE);

    lock = std::unique_lock<std::mutex>(mutex);

    // Start up a thread for receiving callbacks from the pipeline's bus
    thread_running = false;
    thread = std::thread(MediaPlayerPrivate::MainloopThread, this);

    // Wait until the thread is actually created
    cond.wait(lock, [this] { return thread_running; });

    if (DBusInit() < 0)
        return false;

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

bool MediaPlayerPrivate::SetSource(std::string deviceName, std::string deviceInfo) {

    int i;
    gsize size;
    GstCaps * caps = gst_caps_from_string(deviceInfo.c_str());
    if (caps != NULL )
        size = gst_caps_get_size(caps);
    else
        return false;

    for (i = 0; i < size; ++i) {
        GstStructure *s = gst_caps_get_structure(caps, i);
        if (gst_structure_has_name(s, "audio/x-raw"))
            isPcm = TRUE;
        else if (gst_structure_has_name(s, "audio/x-dsd"))
            isDsd = TRUE;

        GST_CAT_DEBUG(GST_CAT_DEFAULT, "\t%s %s\n", (i == 0) ? "caps  :" : "       ", deviceInfo.c_str());

    }

    g_object_set(G_OBJECT(pulsedirectsrc), "device", deviceName.c_str(), NULL );
    g_object_set(G_OBJECT(caps_filter), "caps", caps, NULL );
    return true;
}
bool MediaPlayerPrivate::SetSource(std::string uri) {
    if (set_source_buffer_) {
        return false;
    }

    if (!gst_uri_is_valid(uri.c_str()))
        return false;

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline), GST_STATE_READY);

    if (ret == GST_STATE_CHANGE_SUCCESS) {
        g_object_set(uridecodebin, "uri", uri.c_str(), NULL);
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
    g_object_set(uridecodebin, "uri", "appsrc://", NULL);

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

        EmitPropertyChangeSignal("LoopStatus");
    }
}

bool MediaPlayerPrivate::GetShuffleStatus() {
    return shuffle_status_;
}

void MediaPlayerPrivate::SetShuffleStatus(bool status) {
    if (onShuffleStatusChange && (shuffle_status_ != status)) {
        shuffle_status_ = status;

        onShuffleStatusChange(status);

        EmitPropertyChangeSignal("Shuffle");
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

    EmitPropertyChangeSignal("MinimumRate");
    EmitPropertyChangeSignal("MaximumRate");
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

    EmitPropertyChangeSignal("Rate");
    return true;
}

bool MediaPlayerPrivate::SetRate(double rate G_GNUC_UNUSED, std::chrono::seconds position G_GNUC_UNUSED) {
    // TODO: Check if the type is application source buffer, valid position value and set the rate on the pipeline
    return true;
}

bool MediaPlayerPrivate::SetRate(double rate G_GNUC_UNUSED, uint64_t offset G_GNUC_UNUSED) {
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

        EmitSeekedSignal(position.count() / 1000);
        return MediaPlayer::Result::Success;
    }

    /* for unknown format seek the duration may be -1 check for is_seekable */
    if (position <= GetDuration() || IsSeekable()) {
        if (gst_element_seek(GST_ELEMENT(pipeline), 1.0, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH, GST_SEEK_TYPE_SET,
                start, GST_SEEK_TYPE_NONE, GST_CLOCK_TIME_NONE)) {
            EmitSeekedSignal(position.count() / 1000);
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
                // AVS Speech Reponses are MONO, Remap channels for better user experience
                if (priv->stream_type != MediaPlayer::StreamType::VoiceUI) {
                    // Set pulseaudio stream with PA_STREAM_NO_REMAP_CHANNELS
                    // Don't remap channels by their name, instead map them simply by their index
                    g_object_set(element, "stream-flags", 0x00000010, NULL);
                }
            }  // else if (priv->channel_count > 2){
               // Set pulseaudio stream with PA_STREAM_NO_REMIX_CHANNELS to not
               // upmix or downmix them to related channels
               //g_object_set(element, "stream-flags", 0x00000020, NULL);
            //}
        }
    }
}

void MediaPlayerPrivate::UriDecodeBinPadAdded(GstElement *dec, GstPad *pad, gpointer data)
{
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

#ifdef ENABLE_LIVE_SRC
void  MediaPlayerPrivate::create_virtualx_postproc_bin()
{
    GstPad *pad;

    virtualx_postproc_bin = gst_bin_new("Virtualx-PostProc-Bin");
    g_assert(virtualx_postproc_bin);
    g_object_ref_sink(virtualx_postproc_bin);

    soundx = gst_element_factory_make("soundx", "soundx");
    if (soundx) {
        g_object_set(G_OBJECT(soundx), "soundx-out-mode", 4, NULL);
        is_soundx_plugin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "DTS Soundx not found! Soundx post processing is disabled");
        soundx = gst_element_factory_make("identity", "soundx_passthrough");
        is_soundx_plugin_available = FALSE;
    }

    mcdyn = gst_element_factory_make("mcdyn", "mcdynamics");
    if (mcdyn) {
        g_object_set(G_OBJECT(mcdyn), "mcd-mbhl-mvol-step", 100, NULL);
        is_mcdyn_plugin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "DTS mcdynamics not found! mcdynamics post processing is disabled");
        mcdyn = gst_element_factory_make("identity", "mcdynamics_passthrough");
        is_mcdyn_plugin_available = FALSE;
    }

    GST_DEBUG_OBJECT (virtualx_postproc_bin, "adding %" GST_PTR_FORMAT, soundx);
    gst_bin_add(GST_BIN(virtualx_postproc_bin), soundx);

    GST_DEBUG_OBJECT (virtualx_postproc_bin, "adding %" GST_PTR_FORMAT, mcdyn);
    gst_bin_add(GST_BIN(virtualx_postproc_bin), mcdyn);

    /* ghost src and sink pads for dolby_postproc_bin */
    pad = gst_element_get_static_pad(soundx, "sink");
    gst_element_add_pad(virtualx_postproc_bin, gst_ghost_pad_new("sink", pad));
    gst_object_unref(pad);
    pad = gst_element_get_static_pad(mcdyn, "src");
    gst_element_add_pad(virtualx_postproc_bin, gst_ghost_pad_new("src", pad));
    gst_object_unref(pad);

    GST_DEBUG_OBJECT(virtualx_postproc_bin, "linking..soundx->mcdyn");
    if (!gst_element_link_pads(soundx, "src", mcdyn, "sink")) {
        g_printerr("Could not link soundx to mcdyn \n");

    }

}

void MediaPlayerPrivate::create_dolby_postproc_bin ()
{
    GstPad *pad;

    dolby_postproc_bin = gst_bin_new("Dolby-PostProc-Bin");
    g_assert(dolby_postproc_bin);
    g_object_ref_sink(dolby_postproc_bin);

    dap = gst_element_factory_make("dap", "dap");
    if (dap) {
        is_dap_plugin_available = TRUE;
    }
    else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby DAP not found! DAP post processing is disabled");
        dap = gst_element_factory_make("identity", "dap_passthrough");
        g_object_set(G_OBJECT(dap), "signal-handoffs", FALSE, NULL);
        is_dap_plugin_available = FALSE;
    }

    if (is_dap_plugin_available)
        datdownmix = gst_element_factory_make("datdownmix", "datdownmix");

    if (datdownmix == NULL) {
        datdownmix = gst_element_factory_make("identity", "datdownmix_passthrough");
        g_object_set(G_OBJECT(datdownmix), "signal-handoffs", FALSE, NULL);
    }

    if (is_dap_plugin_available)
        audioresampler = gst_element_factory_make("audioresampler", "audioresampler");

    if (audioresampler)
        g_object_set(G_OBJECT(audioresampler), "mode", 1, NULL );
    else {
        audioresampler = gst_element_factory_make("identity", "audioresampler_passthrough");
        g_object_set(G_OBJECT(audioresampler), "signal-handoffs", FALSE, NULL);
    }

    GST_DEBUG_OBJECT (dolby_postproc_bin, "adding %" GST_PTR_FORMAT, dap);
    gst_bin_add(GST_BIN(dolby_postproc_bin), dap);

    GST_DEBUG_OBJECT (dolby_postproc_bin, "adding %" GST_PTR_FORMAT, datdownmix);
    gst_bin_add(GST_BIN(dolby_postproc_bin), datdownmix);

    GST_DEBUG_OBJECT (dolby_postproc_bin, "adding %" GST_PTR_FORMAT, audioresampler);
    gst_bin_add(GST_BIN(dolby_postproc_bin), audioresampler);

    /* ghost src and sink pads for dolby_postproc_bin */
    pad = gst_element_get_static_pad(audioresampler, "sink");
    gst_element_add_pad(dolby_postproc_bin, gst_ghost_pad_new("sink", pad));
    gst_object_unref(pad);
    pad = gst_element_get_static_pad(dap, "src");
    gst_element_add_pad(dolby_postproc_bin, gst_ghost_pad_new("src", pad));
    gst_object_unref(pad);

    GST_DEBUG_OBJECT(dolby_postproc_bin, "linking..audioresampler->datdownmix");
    if (!gst_element_link_pads(audioresampler, "src", datdownmix, "sink")) {
        g_printerr("Could not link audioresampler to datdownmix\n");
        return;
    }

    GST_DEBUG_OBJECT(dolby_postproc_bin, "linking..datdownmix->dap");
    if (!gst_element_link_pads(datdownmix, "src", dap, "sink")) {
        g_printerr("Could not link datdownmix to dap\n");
    }
}
void MediaPlayerPrivate::create_decoder_bin()
{
    GstPad *pad;

    /* create result bin */
    bin = gst_bin_new("Decoder-Bin");
    g_assert(bin);
    g_object_ref_sink(bin);

    /* create elements  */
    ddpdec = gst_element_factory_make("ddpdec", "ddp_decoder");
    if (ddpdec) {
        g_object_ref_sink(ddpdec);
        if (!disable_ddp_force_timeslice_decoding)
            g_object_set(G_OBJECT(ddpdec), "force-timeslice-decoding", true, NULL );
            is_ddpdec_plugin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby Digital Plus decoder not found! All the ddp buffers will be dropped");
        ddpdec = gst_element_factory_make("valve", "ddp_decoder_valve");
        g_object_set(G_OBJECT(ddpdec), "drop", TRUE, NULL );
        is_ddpdec_plugin_available = FALSE;
    }

    matdec = gst_element_factory_make("matdec", "mat_decoder");
    if (matdec) {
        g_object_ref_sink(matdec);
        is_matdec_plugin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby MAT decoder not found! All the MAT buffers will be dropped");
        matdec = gst_element_factory_make("valve", "mat_decoder_valve");
        g_object_set(G_OBJECT(matdec), "drop", TRUE, NULL );
        is_matdec_plugin_available = FALSE;
    }

    thdec = gst_element_factory_make("thdec", "truehd_decoder");
    if (thdec) {
        is_thdec_plugin_available = TRUE;
    } else {
        thdec = gst_element_factory_make("identity", "truehd_decoder_passthrough");
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby TrueHD decoder not found! All the TrueHD buffers will be dropped");
        is_thdec_plugin_available = FALSE;
    }

    dtsxdec = gst_element_factory_make("dtsxdec", "dtsx_decoder");
    if (dtsxdec) {
        g_object_set(G_OBJECT(dtsxdec), "spkrout", dts_spkr_mask, NULL );
        g_object_set(G_OBJECT(dtsxdec), "sett1ccmode", sett1ccmode, NULL );
        g_object_set(G_OBJECT(dtsxdec), "extpp_basslevel", extpp_basslevel, NULL );
        g_object_set(G_OBJECT(dtsxdec), "extpp_dynamics", extpp_dynamics, NULL );
        g_object_set(G_OBJECT(dtsxdec), "extpp_speakersize", extpp_speakersize, NULL );
        g_object_set(G_OBJECT(dtsxdec), "small-speaker-mask", tbhdx_small_spkr_mask, NULL );
        is_dtsdec_plugin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "DTS decoder not found! All the dts buffers will be dropped");
        dtsxdec = gst_element_factory_make("valve", "dtsx_decoder_valve");
        g_object_set(G_OBJECT(dtsxdec), "drop", TRUE, NULL );
        g_object_ref_sink(dtsxdec);
        is_dtsdec_plugin_available = FALSE;
    }

    oar = gst_element_factory_make("oar", "oar");
    if (oar) {
        g_object_ref_sink(oar);
        g_object_set(G_OBJECT(oar), "speaker-bitfield", 1039, NULL );
        is_oar_plugin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby OAR not found! Atmos processing is disabled");
        oar = gst_element_factory_make("identity", "oar_passthrough");
        g_object_set(G_OBJECT(oar), "signal-handoffs", FALSE, NULL);
        g_object_ref_sink(oar);
        is_oar_plugin_available = FALSE;
    }

    decbin = gst_element_factory_make("decodebin", "decoderbin");
    if (decbin) {
        g_object_ref_sink(decbin);
        //g_signal_connect(decbin, "pad-added", G_CALLBACK(new_dec_pad_cb), this);
        is_dec_bin_available = TRUE;
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Decode bin not found! All the non dolby encoded buffers will be dropped");
        decbin = gst_element_factory_make("valve", "decbin_parser_valve");
        g_object_set(G_OBJECT(decbin), "drop", TRUE, NULL );
        g_object_ref_sink(decbin);
        is_dec_bin_available = FALSE;
    }

    identity_src = gst_element_factory_make("identity", "identity_src");
    g_assert(identity_src);
    g_object_set(G_OBJECT(identity_src), "signal-handoffs", FALSE, NULL);

    identity_sink = gst_element_factory_make("identity", "identity_sink");
    g_assert(identity_sink);
    g_object_set(G_OBJECT(identity_sink), "signal-handoffs", FALSE, NULL);
    create_decoder_bin();
    /* Create default graph */
    switch (dolby_graph) {
        case GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Creating graph : GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP");
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, identity_src);
            gst_bin_add(GST_BIN(bin), identity_src);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, ddpdec);
            gst_bin_add(GST_BIN(bin), ddpdec);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, oar);
            gst_bin_add(GST_BIN(bin), oar);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, dolby_postproc_bin);
            gst_bin_add(GST_BIN(bin), dolby_postproc_bin);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, identity_sink);
            gst_bin_add(GST_BIN(bin), identity_sink);
            GST_DEBUG_OBJECT(bin, "linking..identity_src->ddpdec");
            if (!gst_element_link_pads(identity_src, "src", ddpdec, "sink")) {
                g_printerr("Could not link identity_src to ddpdec\n");
                exit(-1);
            }

            GST_DEBUG_OBJECT(bin, "linking..ddpdec->oar");
            if (!gst_element_link_pads(ddpdec, "src", oar, "sink")) {
                g_printerr("Could not link ddpdec to oar\n");
                exit(-1);
            }

            GST_DEBUG_OBJECT(bin, "linking..oar->dolby_postproc_bin");
            if (!gst_element_link_pads(oar, "src", dolby_postproc_bin, "sink")) {
                g_printerr("Could not link oar to dolby_postproc_bin\n");
                exit(-1);
            }

            GST_DEBUG_OBJECT(bin, "linking..dolby_postproc_bin->identity_sink");
            if (!gst_element_link_pads(dolby_postproc_bin, "src", identity_sink, "sink")) {
                g_printerr("Could not link dolby_postproc_bin to identity_sink\n");
                exit(-1);
            }
        break;
        case GST_GRAPH_TYPE_DOLBY_DEC_DAP:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Creating graph : GST_GRAPH_TYPE_DOLBY_DEC_DAP");
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, identity_src);
            gst_bin_add(GST_BIN(bin), identity_src);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, ddpdec);
            gst_bin_add(GST_BIN(bin), ddpdec);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, dolby_postproc_bin);
            gst_bin_add(GST_BIN(bin), dolby_postproc_bin);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, identity_sink);
            gst_bin_add(GST_BIN(bin), identity_sink);

            GST_DEBUG_OBJECT(bin, "linking..identity_src->ddpdec");
            if (!gst_element_link_pads(identity_src, "src", ddpdec, "sink")) {
                g_printerr("Could not link identity_src to ddpdec\n");
                exit(-1);
            }

            GST_DEBUG_OBJECT(bin, "linking..ddpdec->dolby_postproc_bin");
            if (!gst_element_link_pads(ddpdec, "src", dolby_postproc_bin, "sink")) {
                g_printerr("Could not link ddpdec to dolby_postproc_bin\n");
                exit(-1);
            }

            GST_DEBUG_OBJECT(bin, "linking..dolby_postproc_bin->identity_sink");
            if (!gst_element_link_pads(dolby_postproc_bin, "src", identity_sink, "sink")) {
                g_printerr("Could not link dolby_postproc_bin to identity_sink\n");
                exit(-1);
            }
        break;
        case GST_GRAPH_TYPE_DOLBY_DEC_ONLY:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Creating graph : GST_GRAPH_TYPE_DOLBY_DEC_ONLY");
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, identity_src);
            gst_bin_add(GST_BIN(bin), identity_src);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, ddpdec);
            gst_bin_add(GST_BIN(bin), ddpdec);
            GST_DEBUG_OBJECT (bin, "adding %" GST_PTR_FORMAT, identity_sink);
            gst_bin_add(GST_BIN(bin), identity_sink);
            GST_DEBUG_OBJECT(bin, "linking..identity_src->ddpdec");
            if (!gst_element_link_pads(identity_src, "src", ddpdec, "sink")) {
                g_printerr("Could not link identity_src to ddpdec\n");
                exit(-1);
            }

            GST_DEBUG_OBJECT(bin, "linking..ddpdec->identity_sink");
            if (!gst_element_link_pads(ddpdec, "src", identity_sink, "sink")) {
                g_printerr("Could not link ddpdec to identity_sink\n");
                exit(-1);
            }
        break;
        default:
        break;
    }

    cur_codec_type = GST_CODEC_TYPE_DDP;

    /* ghost src and sink pads */
    pad = gst_element_get_static_pad(identity_src, "sink");
    gst_element_add_pad(bin, gst_ghost_pad_new("sink", pad));
    gst_object_unref(pad);

    pad = gst_element_get_static_pad(identity_sink, "src");
    gst_element_add_pad(bin, gst_ghost_pad_new("src", pad));
    gst_object_unref(pad);

}

#endif
}  // namespace adk
