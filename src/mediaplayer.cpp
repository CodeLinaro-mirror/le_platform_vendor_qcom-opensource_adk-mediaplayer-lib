/*
 * Copyright (c) 2018, The Linux Foundation. All rights reserved.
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

#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include <glib-unix.h>
#include <systemd/sd-bus.h>
#include <condition_variable>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <thread>

#include <adk/mediaplayer.h>

#define TMP_PATH "/tmp"

namespace adk {

struct MediaPlayerPrivate {
    GstPipeline *pipeline;
    GstAppSrc *appsrc;
    GstCaps *caps;
    GstElement *pulse_sink;
    bool set_source_buffer_ = false;
    bool is_raw_format_ = false;

    std::thread thread;
    std::mutex mutex;
    std::condition_variable cond;

    GMainLoop *main_loop;
    GMainContext *thread_main_context;

    sd_bus_slot *slot = NULL, *player_slot = NULL, *vm_match_slot = NULL;
    sd_bus *d_bus = NULL;
    GSource *source;

    std::map<MediaPlayer::Tag, std::string> metadata;
    GstTagList *tags;
    MediaPlayer::StreamType stream_type;
    std::string app_name;
    bool mute_state = false;
    double volume = 1.0;
    bool local_cover_art = false;
    std::chrono::nanoseconds seek_offset = std::chrono::nanoseconds(0);
    bool skip_async = false;
    MediaPlayer::LoopMode loop_mode_ = MediaPlayer::LoopMode::None;
    bool shuffle_status_ = false;

    std::function<void(MediaPlayer::ErrorType error_type, std::string error_msg, std::string debug_msg)> onError;
    std::function<void(void)> onAsyncDone;
    std::function<void(void)> onEndOfStream;
    std::function<void(MediaPlayer::State new_state)> onStateChanged;
    std::function<void(void)> onMetadataChanged;
    std::function<void(size_t size)> needData;
    std::function<void(void)> enoughData;
    std::function<void(uint64_t offset)> seekData;
    std::function<void(void)> onNext;
    std::function<void(void)> onPrevious;
    std::function<void(MediaPlayer::LoopMode)> onLoopModeChange;
    std::function<void(bool)> onShuffleStatusChange;
    std::function<void(unsigned int buffering_percent)> onBuffering;
    std::function<void(bool mute_state)> onMuteUpdated;
    std::function<void(double volume)> onVolumeUpdated;
};

static MediaPlayer::State StateToEnum(GstState state) {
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

static void MetadataChanged(MediaPlayerPrivate *priv) {
    if (priv->onMetadataChanged) {
        priv->onMetadataChanged();
    }

    if (priv->d_bus && priv->player_slot) {
        sd_bus_emit_properties_changed(priv->d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "Metadata", NULL);
    }
}

static void StateChanged(MediaPlayerPrivate *priv, MediaPlayer::State state) {
    if (priv->onStateChanged) {
        priv->onStateChanged(state);
    }

    if (priv->d_bus && priv->player_slot) {
        sd_bus_emit_properties_changed(priv->d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "PlaybackStatus", NULL);
    }
}

static gboolean BusCallback(GstBus *bus G_GNUC_UNUSED, GstMessage *msg, gpointer data) {
    auto priv = (MediaPlayerPrivate *)data;

    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_ERROR: {
            gchar *debug;
            GError *error;

            gst_message_parse_error(msg, &error, &debug);

            if (priv->onError)
                priv->onError(MediaPlayer::GENERAL, error->message, debug);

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
            StateChanged(priv, MediaPlayer::State::Stopped);

            if (priv->onEndOfStream)
                priv->onEndOfStream();
            break;
        }

        case GST_MESSAGE_STATE_CHANGED: {
            if (GST_MESSAGE_SRC(msg) == GST_OBJECT(priv->pipeline)) {
                GstState new_state, pending_state;
                gst_message_parse_state_changed(msg, NULL, &new_state, &pending_state);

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
                            StateChanged(priv, MediaPlayer::State::Playing);
                            break;

                        case GST_STATE_PAUSED:
                            StateChanged(priv, MediaPlayer::State::Paused);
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
            gst_message_parse_tag(msg, &priv->tags);
            MetadataChanged(priv);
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

MediaPlayer::MediaPlayer()
    : priv_(new MediaPlayerPrivate()) {
}

static gboolean MainloopIsRunning(MediaPlayerPrivate *priv) {
    // Wake up Create() now that the mainloop is running
    priv->cond.notify_one();

    return FALSE;
}

static gboolean ProcessDBusRequest(gint fd G_GNUC_UNUSED, GIOCondition cond G_GNUC_UNUSED, MediaPlayerPrivate *priv) {
    // Process requests
    int r = sd_bus_process(priv->d_bus, NULL);

    if (r < 0 && priv->onError) {
        priv->onError(MediaPlayer::GENERAL, strerror(-r), {});
    }

    return TRUE;
}

static void MainloopThread(std::shared_ptr<MediaPlayerPrivate> priv) {
    g_main_context_push_thread_default(priv->thread_main_context);

    auto *idle_source = g_idle_source_new();
    g_source_set_callback(idle_source, (GSourceFunc)MainloopIsRunning, priv.get(), NULL);
    g_source_attach(idle_source, priv->thread_main_context);

    auto *bus = gst_pipeline_get_bus(priv->pipeline);
    gst_bus_add_watch(bus, BusCallback, priv.get());
    gst_object_unref(bus);

    g_main_loop_run(priv->main_loop);

    g_source_destroy(idle_source);
    g_main_context_pop_thread_default(priv->thread_main_context);
    g_source_unref(idle_source);
}

static const char *enum_to_string(MediaPlayer::StreamType type) {
    switch (type) {
        case MediaPlayer::Music:
            return "music";
        case MediaPlayer::Cue:
            return "cue";
        case MediaPlayer::Tone:
            return "tone";
        case MediaPlayer::Alarm:
            return "alarm";
        case MediaPlayer::VoiceUI:
            return "voiceui";
        case MediaPlayer::Call:
            return "call";
        default:
            return "unknown";
    }
}

static int method_next(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    player->Next();

    return sd_bus_reply_method_return(m, NULL);
}

static int method_previous(sd_bus_message *m, void *userdata G_GNUC_UNUSED, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    player->Previous();

    return sd_bus_reply_method_return(m, NULL);
}

static int method_play(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    MediaPlayer::Result res = player->Play();

    if (res == MediaPlayer::Failure) {
        return -1;
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_pause(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    MediaPlayer::Result res = player->Pause();

    if (res == MediaPlayer::Failure) {
        return -1;
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_play_pause(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    if (player->GetState() == MediaPlayer::State::Playing) {
        MediaPlayer::Result res = player->Pause();

        if (res == MediaPlayer::Failure)
            return -1;
    } else {
        MediaPlayer::Result res = player->Play();

        if (res == MediaPlayer::Failure)
            return -1;
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_stop(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    MediaPlayer::Result res = player->Stop();

    if (res == MediaPlayer::Failure) {
        return -1;
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_open_uri(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);
    const char *uri;

    int r = sd_bus_message_read(m, "s", &uri);
    if (r < 0) {
        return r;
    }

    if (player->SetSource(uri) == false) {
        return -1;
    }

    if (player->Play() == MediaPlayer::Failure) {
        return -1;
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_seek(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);
    int64_t t;
    std::chrono::nanoseconds time;

    int r = sd_bus_message_read(m, "x", &t);
    if (r < 0) {
        return r;
    }

    time = player->GetPosition() + std::chrono::microseconds(t);

    // when seeked time is within duration
    if (time <= player->GetDuration() && time >= std::chrono::nanoseconds(0)) {
        if (player->Seek(time) == MediaPlayer::Failure) {
            return -1;
        }
    }

    // when seeked time is beyond duration
    if (time > player->GetDuration()) {
        player->Next();
    }

    // when seeked time is before duration
    if (time < std::chrono::nanoseconds(0)) {
        if (player->Seek(std::chrono::nanoseconds(0)) == MediaPlayer::Failure) {
            return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_set_position(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);
    int64_t t;
    std::chrono::nanoseconds time;
    char *track_id;

    int r = sd_bus_message_read(m, "ox", &track_id, &t);
    if (r < 0) {
        return r;
    }

    time = std::chrono::microseconds(t);

    if (time <= player->GetDuration() && time >= std::chrono::nanoseconds(0) && strcmp(track_id, "/org/mpris/MediaPlayer2/Track/0") == 0) {
        if (player->Seek(time) == MediaPlayer::Failure) {
            return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int property_get_playback_status(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    const char *state;

    switch (player->GetState()) {
        case MediaPlayer::State::Playing:
            state = "Playing";
            break;

        case MediaPlayer::State::Paused:
            state = "Paused";
            break;

        case MediaPlayer::State::Stopped:
            state = "Stopped";
            break;
    }

    return sd_bus_message_append(reply, "s", state);
}

static int property_get_loop_status(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    const char *loop_status;

    switch (player->GetLoopMode()) {
        case MediaPlayer::LoopMode::None:
            loop_status = "None";
            break;

        case MediaPlayer::LoopMode::Track:
            loop_status = "Track";
            break;

        case MediaPlayer::LoopMode::Playlist:
            loop_status = "Playlist";
            break;
    }

    return sd_bus_message_append(reply, "s", loop_status);
}

static int property_set_loop_status(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    const char *loop_status;

    int r = sd_bus_message_read(reply, "s", &loop_status);
    if (r < 0) {
        return r;
    }

    MediaPlayer::LoopMode loop;

    if (strcmp(loop_status, "None") == 0)
        loop = MediaPlayer::LoopMode::None;
    else if (strcmp(loop_status, "Track") == 0)
        loop = MediaPlayer::LoopMode::Track;
    else if (strcmp(loop_status, "Playlist") == 0)
        loop = MediaPlayer::LoopMode::Playlist;

    player->SetLoopMode(loop);

    return r;
}

static int property_get_shuffle(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    return sd_bus_message_append(reply, "b", player->GetShuffleStatus());
}

static int property_set_shuffle(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    int shuffle;

    int r = sd_bus_message_read(reply, "b", &shuffle);
    if (r < 0) {
        return r;
    }

    bool shuffle_status = shuffle ? true : false;
    player->SetShuffleStatus(shuffle_status);

    return r;
}

static int property_get_position(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);

    auto position = std::chrono::duration_cast<std::chrono::microseconds>(player->GetPosition());

    return sd_bus_message_append(reply, "x", position.count());
}

static int property_get_metadata(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayer *player = static_cast<MediaPlayer *>(userdata);
    const char *tag, *value;

    std::map<MediaPlayer::Tag, std::string> m = player->GetMetadata();

    int r = sd_bus_message_open_container(reply, SD_BUS_TYPE_ARRAY, "{sv}");
    if (r < 0)
        return r;

    for (auto it : m) {
        switch (it.first) {
            case MediaPlayer::Tag::CoverArt:
                tag = "mpris:artUrl";
                break;

            case MediaPlayer::Tag::Duration:
                tag = "mpris:length";
                break;

            case MediaPlayer::Tag::Album:
                tag = "xesam:album";
                break;

            case MediaPlayer::Tag::Artist:
                tag = "xesam:artist";
                break;

            case MediaPlayer::Tag::AudioBitrate:
                tag = "xesam:audioBPM";
                break;

            case MediaPlayer::Tag::Genre:
                tag = "xesam:genre";
                break;

            case MediaPlayer::Tag::Title:
                tag = "xesam:title";
                break;

            case MediaPlayer::Tag::Url:
                tag = "xesam:url";
                break;

            case MediaPlayer::Tag::Channels:
                tag = "xesam:audioChannels";
                break;

            case MediaPlayer::Tag::SampleFormat:
                tag = "adk:SampleFormat";
                break;

            case MediaPlayer::Tag::SampleRate:
                tag = "xesam:audioSampleRate";
                break;

            default:
                /* Unknown tag, we just skip it */
                continue;
        }

        r = sd_bus_message_open_container(reply, SD_BUS_TYPE_DICT_ENTRY, "sv");
        if (r < 0)
            return r;

        r = sd_bus_message_append_basic(reply, 's', tag);
        if (r < 0)
            return r;

        value = it.second.c_str();

        if (strcmp(tag, "xesam:album") == 0 || strcmp(tag, "xesam:title") == 0 || strcmp(tag, "xesam:url") == 0 || strcmp(tag, "mpris:artUrl") == 0 || strcmp(tag, "adk:SampleFormat") == 0) {
            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "s");
            if (r < 0)
                return r;

            r = sd_bus_message_append_basic(reply, 's', value);
            if (r < 0)
                return r;

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;
        } else if (strcmp(tag, "mpris:length") == 0 || strcmp(tag, "xesam:audioBPM") == 0 || strcmp(tag, "xesam:audioSampleRate") == 0 || strcmp(tag, "xesam:audioChannels") == 0) {
            uint64_t tmp;

            sscanf(value, "%lu", &tmp);

            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "t");
            if (r < 0)
                return r;

            r = sd_bus_message_append(reply, "t", tmp);
            if (r < 0)
                return r;

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;
        } else if (strcmp(tag, "xesam:artist") == 0 || strcmp(tag, "xesam:genre") == 0) {
            std::istringstream ss(value);
            std::string tmp;

            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "as");
            if (r < 0)
                return r;

            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_ARRAY, "s");
            if (r < 0)
                return r;

            while (std::getline(ss, tmp, ',')) {
                r = sd_bus_message_append_basic(reply, 's', tmp.c_str());
                if (r < 0)
                    return r;
            }

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;
        }

        r = sd_bus_message_close_container(reply);
        if (r < 0)
            return r;
    }

    r = sd_bus_message_open_container(reply, SD_BUS_TYPE_DICT_ENTRY, "sv");
    if (r < 0)
        return r;

    r = sd_bus_message_append_basic(reply, 's', "mpris:trackid");
    if (r < 0)
        return r;

    r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "s");
    if (r < 0)
        return r;

    r = sd_bus_message_append_basic(reply, 's', "/org/mpris/MediaPlayer2/Track/0");
    if (r < 0)
        return r;

    r = sd_bus_message_close_container(reply);
    if (r < 0)
        return r;

    r = sd_bus_message_close_container(reply);
    if (r < 0)
        return r;

    return sd_bus_message_close_container(reply);
}

// The vtable of our little object, implements the org.mpris.MediaPlayer2 interface
static const sd_bus_vtable root_mediaplayer_vtable[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_VTABLE_END};

// The vtable of our little object, implements the org.mpris.MediaPlayer2.Player interface
static const sd_bus_vtable mediaplayer_vtable[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("Next", NULL, NULL, method_next, 0),
    SD_BUS_METHOD("Previous", NULL, NULL, method_previous, 0),
    SD_BUS_METHOD("Play", NULL, NULL, method_play, 0),
    SD_BUS_METHOD("Pause", NULL, NULL, method_pause, 0),
    SD_BUS_METHOD("PlayPause", NULL, NULL, method_play_pause, 0),
    SD_BUS_METHOD("Stop", NULL, NULL, method_stop, 0),
    SD_BUS_METHOD("OpenUri", "s", NULL, method_open_uri, 0),
    SD_BUS_METHOD("Seek", "x", NULL, method_seek, 0),
    SD_BUS_METHOD("SetPosition", "ox", NULL, method_set_position, 0),
    SD_BUS_PROPERTY("PlaybackStatus", "s", property_get_playback_status, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("LoopStatus", "s", property_get_loop_status, property_set_loop_status, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Shuffle", "b", property_get_shuffle, property_set_shuffle, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("Position", "x", property_get_position, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("Metadata", "a{sv}", property_get_metadata, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_VTABLE_END};

static int init_mute_cb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    const sd_bus_error *e;
    int r;

    e = sd_bus_message_get_error(m);
    if (e) {
        if (priv->onError)
            priv->onError(MediaPlayer::IPC, e->message, {});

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

static int init_volume_cb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    const sd_bus_error *e;
    double volume = 1.0;
    int r;

    e = sd_bus_message_get_error(m);
    if (e) {
        if (priv->onError)
            priv->onError(MediaPlayer::IPC, e->message, {});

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

static void InitialiseMuteStatus(MediaPlayerPrivate *priv) {
    int r;

    if (priv->d_bus) {
        r = sd_bus_call_method_async(priv->d_bus, NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Get",
            init_mute_cb,
            priv,
            "ss",
            "com.qualcomm.qti.adk.audiomanager.global_controller",
            "Mute");

        if (r < 0) {
            return;
        }
    }

    return;
}

static void InitialiseVolumeStatus(MediaPlayerPrivate *priv) {
    int r;

    if (priv->d_bus) {
        r = sd_bus_call_method_async(priv->d_bus, NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Get",
            init_volume_cb,
            priv,
            "ss",
            "com.qualcomm.qti.adk.audiomanager.global_controller",
            "Volume");

        if (r < 0) {
            return;
        }
    }

    return;
}

static int properties_changed_cb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = (MediaPlayerPrivate *)userdata;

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

static int DBusInit(std::string app_name, std::shared_ptr<MediaPlayerPrivate> priv) {
    int res;
    std::string rule("type='signal',sender='com.qualcomm.qti.adk.audiomanager',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'");

    do {
        // Connect to the user bus this time
        res = sd_bus_open_user(&priv->d_bus);

        if (res < 0) {
            break;
        }

        /// Take a well-known service name so that clients can find us
        res = sd_bus_request_name(priv->d_bus, ("org.mpris.MediaPlayer2." + app_name).c_str(), 0);

        if (res < 0) {
            break;
        }

        /// Add a match for properties changed for Volume and Mute property.
        res = sd_bus_add_match(priv->d_bus, &priv->vm_match_slot, rule.c_str(), properties_changed_cb, priv.get());

        if (res < 0) {
            break;
        }

        priv->source = g_unix_fd_source_new(sd_bus_get_fd(priv->d_bus), G_IO_IN);
        g_source_set_callback(priv->source, (GSourceFunc)ProcessDBusRequest, priv.get(), NULL);
        g_source_attach(priv->source, priv->thread_main_context);
    } while (false);

    if (res < 0) {
        if (priv->d_bus) {
            sd_bus_unref(priv->d_bus);
            priv->d_bus = NULL;
        }

        if (priv->vm_match_slot) {
            sd_bus_slot_unref(priv->vm_match_slot);
            priv->vm_match_slot = NULL;
        }
    }

    return res;
}

static void MPRISInit(std::shared_ptr<MediaPlayerPrivate> priv, std::unique_ptr<MediaPlayer> &player) {
    int res;

    do {
        if (priv->d_bus) {
            res = sd_bus_add_object_vtable(priv->d_bus,
                &priv->slot,
                "/org/mpris/MediaPlayer2",  // object path
                "org.mpris.MediaPlayer2",   // interface name
                root_mediaplayer_vtable,
                NULL);

            if (res < 0) {
                break;
            }

            res = sd_bus_add_object_vtable(priv->d_bus,
                &priv->player_slot,
                "/org/mpris/MediaPlayer2",        // object path
                "org.mpris.MediaPlayer2.Player",  // interface name
                mediaplayer_vtable,
                player.get());

            if (res < 0) {
                break;
            }
        }
    } while (false);

    if (res < 0) {
        if (priv->slot) {
            sd_bus_slot_unref(priv->slot);
            priv->slot = NULL;
        }

        if (priv->player_slot) {
            sd_bus_slot_unref(priv->player_slot);
            priv->player_slot = NULL;
        }
    }

    return;
}

static void InitGlobalSetting(std::shared_ptr<MediaPlayerPrivate> priv) {
    /// Gets the initial value of Mute status.
    InitialiseMuteStatus(priv.get());

    /// Gets the initial value of Volume.
    InitialiseVolumeStatus(priv.get());

    return;
}

static MediaPlayer::Result GstToMediaPlayerResult(GstStateChangeReturn ret) {
    auto res = MediaPlayer::Failure;

    switch (ret) {
        case GST_STATE_CHANGE_SUCCESS:
            res = MediaPlayer::Success;
            break;

        case GST_STATE_CHANGE_ASYNC:
            res = MediaPlayer::Async;
            break;

        case GST_STATE_CHANGE_FAILURE:
            res = MediaPlayer::Failure;
            break;

        case GST_STATE_CHANGE_NO_PREROLL:
            res = MediaPlayer::Success;
            break;
    }

    return res;
}

static bool GstFlowReturnToBool(GstFlowReturn ret) {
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

static void FillMetadata(const GstTagList *list, const gchar *tag, gpointer user_data) {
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
            uint64_t bitrate = g_value_get_uint(val);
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

static void cb_need_data(GstAppSrc *src G_GNUC_UNUSED, guint size, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);

    if (priv->needData)
        priv->needData(size);
}

static void cb_enough_data(GstAppSrc *src G_GNUC_UNUSED, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);

    if (priv->enoughData)
        priv->enoughData();
}

static gboolean cb_seek_data(GstAppSrc *src G_GNUC_UNUSED, guint64 offset, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);

    if (priv->seekData) {
        priv->seekData(offset);
        return TRUE;
    }

    return FALSE;
}

static void source_setup(GstElement *pipeline G_GNUC_UNUSED, GstElement *source, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);
    GstAppSrcCallbacks appSrcCbs;

    if (!priv->set_source_buffer_)
        return;

    /* Configure appsrc with caps */
    if (priv->appsrc)
        gst_object_unref(priv->appsrc);
    priv->appsrc = GST_APP_SRC(gst_object_ref(source));

    if (priv->caps)
        gst_app_src_set_caps(priv->appsrc, priv->caps);

    /* Set up Callbacks */
    appSrcCbs.need_data = cb_need_data;
    if (priv->seekData) {
        appSrcCbs.seek_data = cb_seek_data;
        g_object_set(G_OBJECT(priv->appsrc), "stream-type", GST_APP_STREAM_TYPE_SEEKABLE, NULL);
    }
    if (priv->enoughData) {
        appSrcCbs.enough_data = cb_enough_data;
    }

    if (priv->is_raw_format_)
        g_object_set(G_OBJECT(priv->appsrc), "format", GST_FORMAT_TIME, NULL);
    else
        g_object_set(G_OBJECT(priv->appsrc), "format", GST_FORMAT_BYTES, NULL);

    gst_app_src_set_callbacks(priv->appsrc, &appSrcCbs, priv, NULL);
}

std::unique_ptr<MediaPlayer> MediaPlayer::Create(std::string app_name, StreamType type) {
    std::unique_ptr<MediaPlayer> player(new MediaPlayer());

    // Technically this needs to be called just once, but repeated calls will
    // have no effect
    if (!gst_init_check(0, NULL, NULL))
        return nullptr;

    // Creating pipeline with playbin
    player->priv_->pipeline = GST_PIPELINE(gst_element_factory_make("playbin", "player"));

    player->priv_->pulse_sink = gst_element_factory_make("pulsesink", "audiosink");

    g_signal_connect(player->priv_->pipeline, "source-setup", G_CALLBACK(source_setup), player->priv_.get());

    auto *props = gst_structure_new("property",
        "media.role", G_TYPE_STRING, enum_to_string(type),
        NULL);
    g_object_set(player->priv_->pulse_sink, "stream-properties", props, NULL);
    g_object_set(player->priv_->pipeline, "audio-sink", player->priv_->pulse_sink, NULL);
    gst_structure_free(props);

    player->priv_->thread_main_context = g_main_context_new();
    player->priv_->main_loop = g_main_loop_new(player->priv_->thread_main_context, FALSE);

    std::unique_lock<std::mutex> lock(player->priv_->mutex);

    // Start up a thread for receiving callbacks from the pipeline's bus
    player->priv_->thread = std::thread(MainloopThread, player->priv_);

    // Wait until the thread is actually created
    player->priv_->cond.wait(lock);

    player->priv_->stream_type = type;
    player->priv_->app_name = app_name;

    if (DBusInit(app_name, player->priv_) < 0)
        return nullptr;

    if (player->priv_->stream_type == MediaPlayer::StreamType::Music) {
        MPRISInit(player->priv_, player);
    }

    InitGlobalSetting(player->priv_);

    if (player->priv_->pipeline) {
        return player;
    } else {
        return nullptr;
    }
}

static void ClearMetadata(MediaPlayerPrivate *priv) {
    if (priv->local_cover_art == true) {
        //Delete Cover Art only if it's generated by MediaPlayer Library.
        std::remove(priv->metadata[MediaPlayer::Tag::CoverArt].c_str());
        priv->local_cover_art = false;
    }

    if (!priv->metadata.empty())
        priv->metadata.clear();

    if (priv->tags)
        gst_tag_list_unref(priv->tags);

    priv->tags = NULL;
}

static void DBusDeInit(std::shared_ptr<MediaPlayerPrivate> priv) {
    if (priv->slot) {
        sd_bus_slot_unref(priv->slot);
        priv->slot = NULL;
    }

    if (priv->player_slot) {
        sd_bus_slot_unref(priv->player_slot);
        priv->player_slot = NULL;
    }

    if (priv->vm_match_slot) {
        sd_bus_slot_unref(priv->vm_match_slot);
        priv->vm_match_slot = NULL;
    }

    if (priv->d_bus) {
        sd_bus_flush_close_unref(priv->d_bus);
        priv->d_bus = NULL;
    }
}

MediaPlayer::~MediaPlayer() {
    g_main_loop_quit(priv_->main_loop);

    // Wait until the thread has actually shut down
    priv_->thread.join();

    g_main_loop_unref(priv_->main_loop);
    g_main_context_unref(priv_->thread_main_context);

    DBusDeInit(priv_);

    g_source_destroy(priv_->source);
    g_source_unref(priv_->source);

    if (priv_->caps)
        gst_caps_unref(priv_->caps);

    if (priv_->appsrc)
        gst_object_unref(priv_->appsrc);

    if (priv_->pipeline) {
        gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_NULL);
        gst_object_unref(GST_OBJECT(priv_->pipeline));
    }

    ClearMetadata(priv_.get());
}

bool MediaPlayer::SetSource(std::string uri) {
    if (priv_->set_source_buffer_) {
        return false;
    }

    if (!gst_uri_is_valid(uri.c_str()))
        return false;

    auto ret = gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_READY);

    if (ret == GST_STATE_CHANGE_SUCCESS) {
        g_object_set(priv_->pipeline, "uri", uri.c_str(), NULL);
        ClearMetadata(priv_.get());
        return true;
    }

    return false;
}

bool MediaPlayer::SetSource(MediaInfo info, std::function<void(size_t size)> needDataCb, std::function<void(uint64_t offset)> seekDataCb, std::function<void(void)> enoughDataCb) {
    if (!info.format.empty()) {
        priv_->caps = gst_caps_from_string(info.format.c_str());
        priv_->is_raw_format_ = true;
        if (!priv_->caps)
            return false;
    }

    priv_->set_source_buffer_ = true;
    priv_->needData = needDataCb;
    priv_->enoughData = enoughDataCb;
    priv_->seekData = seekDataCb;

    auto ret = gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_READY);
    if (ret != GST_STATE_CHANGE_SUCCESS)
        return false;

    ClearMetadata(priv_.get());

    /* set appsrc to playbin */
    g_object_set(priv_->pipeline, "uri", "appsrc://", NULL);

    return true;
}

bool MediaPlayer::SetSource(std::function<void(size_t size)> needDataCb, std::function<void(uint64_t size)> seekDataCb, std::function<void(void)> enoughDataCb) {
    MediaInfo unknown_media_format;
    unknown_media_format.format.clear();

    priv_->is_raw_format_ = false;
    return SetSource(unknown_media_format, needDataCb, seekDataCb, enoughDataCb);
}

bool MediaPlayer::PushBuffer(void *data, size_t size) {
    auto gst_buffer = gst_buffer_new_and_alloc(size);
    gst_buffer_fill(gst_buffer, 0, data, size);

    auto ret = gst_app_src_push_buffer(GST_APP_SRC(priv_->appsrc), gst_buffer);

    return GstFlowReturnToBool(ret);
}

bool MediaPlayer::PushEndOfStream() {
    auto ret = gst_app_src_end_of_stream(GST_APP_SRC(priv_->appsrc));

    return GstFlowReturnToBool(ret);
}

size_t MediaPlayer::GetBufferLevel() {
    if (!priv_->appsrc)
        return 0;
    else
        return gst_app_src_get_current_level_bytes(priv_->appsrc);
}

bool MediaPlayer::Next() {
    if (priv_->onNext) {
        priv_->onNext();
        return true;
    }

    return false;
}

bool MediaPlayer::Previous() {
    if (priv_->onPrevious) {
        priv_->onPrevious();
        return true;
    }

    return false;
}

MediaPlayer::LoopMode MediaPlayer::GetLoopMode() {
    return priv_->loop_mode_;
}

void MediaPlayer::SetLoopMode(MediaPlayer::LoopMode mode) {
    if (priv_->onLoopModeChange && (priv_->loop_mode_ != mode)) {
        priv_->loop_mode_ = mode;

        priv_->onLoopModeChange(mode);

        if (priv_->d_bus && priv_->player_slot) {
            sd_bus_emit_properties_changed(priv_->d_bus, "/org/mpris/MediaPlayer2",
                "org.mpris.MediaPlayer2.Player", "LoopStatus", NULL);
        }
    }
}

bool MediaPlayer::GetShuffleStatus() {
    return priv_->shuffle_status_;
}

void MediaPlayer::SetShuffleStatus(bool status) {
    if (priv_->onShuffleStatusChange && (priv_->shuffle_status_ != status)) {
        priv_->shuffle_status_ = status;

        priv_->onShuffleStatusChange(status);

        if (priv_->d_bus && priv_->player_slot) {
            sd_bus_emit_properties_changed(priv_->d_bus, "/org/mpris/MediaPlayer2",
                "org.mpris.MediaPlayer2.Player", "Shuffle", NULL);
        }
    }
}

MediaPlayer::Result MediaPlayer::Play() {
    auto ret = gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_PLAYING);
    auto res = GstToMediaPlayerResult(ret);

    return res;
}

MediaPlayer::Result MediaPlayer::Pause() {
    auto ret = gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_PAUSED);
    auto res = GstToMediaPlayerResult(ret);

    return res;
}

MediaPlayer::Result MediaPlayer::Stop() {
    auto ret = gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_NULL);

    StateChanged(priv_.get(), MediaPlayer::State::Stopped);
    ClearMetadata(priv_.get());

    auto res = GstToMediaPlayerResult(ret);

    return res;
}

std::chrono::nanoseconds MediaPlayer::GetDuration() {
    gint64 duration;

    if (gst_element_query_duration(GST_ELEMENT(priv_->pipeline), GST_FORMAT_TIME, &duration)) {
        return std::chrono::nanoseconds(duration);
    } else {
        return std::chrono::nanoseconds(0);
    }
}

std::chrono::nanoseconds MediaPlayer::GetPosition() {
    gint64 position;

    if (gst_element_query_position(GST_ELEMENT(priv_->pipeline), GST_FORMAT_TIME, &position)) {
        return std::chrono::nanoseconds(position);
    } else {
        return std::chrono::nanoseconds(0);
    }
}

bool MediaPlayer::IsSeekable() {
    GstQuery *query;
    gint64 start, end;
    gboolean seekable = false;

    if (priv_->is_raw_format_)
        query = gst_query_new_seeking(GST_FORMAT_TIME);
    else
        query = gst_query_new_seeking(GST_FORMAT_BYTES);

    if (gst_element_query(GST_ELEMENT(priv_->pipeline), query)) {
        gst_query_parse_seeking(query, NULL, &seekable, &start, &end);
        gst_query_unref(query);
    }
    return seekable;
}

MediaPlayer::Result MediaPlayer::Seek(std::chrono::nanoseconds position) {
    auto start = position.count();
    GstState current_state;

    gst_element_get_state(GST_ELEMENT(priv_->pipeline), &current_state, NULL, GST_CLOCK_TIME_NONE);
    if (current_state == GST_STATE_READY || current_state == GST_STATE_NULL) {
        priv_->seek_offset = position;
        return MediaPlayer::Success;
    }

    /* for unknown format seek the duration may be -1 check for IsSeekable */
    if (position <= GetDuration() || IsSeekable()) {
        if (gst_element_seek(GST_ELEMENT(priv_->pipeline), 1.0, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH,
                GST_SEEK_TYPE_SET, start, GST_SEEK_TYPE_NONE, GST_CLOCK_TIME_NONE)) {
            return MediaPlayer::Success;
        }
    }

    return MediaPlayer::Failure;
}

MediaPlayer::State MediaPlayer::GetState() {
    GstState current_state;
    gst_element_get_state(GST_ELEMENT(priv_->pipeline), &current_state, NULL, GST_CLOCK_TIME_NONE);

    return StateToEnum(current_state);
}

std::map<MediaPlayer::Tag, std::string> MediaPlayer::GetMetadata() {
    if (priv_->metadata.empty()) {
        if (priv_->tags) {
            gst_tag_list_foreach(priv_->tags, FillMetadata, priv_.get());
            priv_->metadata[MediaPlayer::Tag::Duration] = std::to_string(GetDuration().count());
        }

        if (priv_->pulse_sink) {
            GstCaps *sink_caps = gst_pad_get_current_caps(gst_element_get_static_pad(priv_->pulse_sink, "sink"));

            const GValue *val = gst_structure_get_value(gst_caps_get_structure(sink_caps, 0), "format");
            if (G_VALUE_HOLDS_STRING(val)) {
                priv_->metadata[MediaPlayer::Tag::SampleFormat] = g_value_get_string(val);
            }

            val = gst_structure_get_value(gst_caps_get_structure(sink_caps, 0), "channels");
            if (G_VALUE_HOLDS_INT(val)) {
                priv_->metadata[MediaPlayer::Tag::Channels] = std::to_string(g_value_get_int(val));
            }

            val = gst_structure_get_value(gst_caps_get_structure(sink_caps, 0), "rate");
            if (G_VALUE_HOLDS_INT(val)) {
                priv_->metadata[MediaPlayer::Tag::SampleRate] = std::to_string(g_value_get_int(val));
            }

            gst_caps_unref(sink_caps);
        }
    }

    return priv_->metadata;
}

void MediaPlayer::SetMetadata(std::map<Tag, std::string> m) {
    ClearMetadata(priv_.get());

    priv_->metadata = m;

    MetadataChanged(priv_.get());

    return;
}

static int method_handler_cb(sd_bus_message *m, void *userdata G_GNUC_UNUSED, sd_bus_error *ret_error G_GNUC_UNUSED) {
    const sd_bus_error *e;
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    e = sd_bus_message_get_error(m);
    if (e) {
        if (priv->onError)
            priv->onError(MediaPlayer::IPC, e->message, {});

        return -1;
    }
    return 1;
}

bool MediaPlayer::GetMute() {
    return priv_->mute_state;
}

bool MediaPlayer::SetMute(bool value) {
    int ret = 0;

    if (priv_->d_bus) {
        ret = sd_bus_call_method_async(priv_->d_bus,
            NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Set",
            method_handler_cb,
            priv_.get(),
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

double MediaPlayer::GetVolume() {
    return priv_->volume;
}

bool MediaPlayer::SetVolume(double value) {
    int ret = 0;

    /** Checks if value is within boundaries i.e. (0-1). */
    value = (value < 0.0) ? 0.0 : (value > 1.0) ? 1.0 : value;

    if (priv_->d_bus) {
        ret = sd_bus_call_method_async(priv_->d_bus, NULL,
            "com.qualcomm.qti.adk.audiomanager",
            "/com/qualcomm/qti/adk/audiomanager/global_controller",
            "org.freedesktop.DBus.Properties",
            "Set",
            method_handler_cb,
            priv_.get(),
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

void MediaPlayer::SetOnErrorCb(std::function<void(ErrorType error_type, std::string error_msg, std::string debug_msg)> onErrorCb) {
    priv_->onError = onErrorCb;
}

void MediaPlayer::SetOnAsyncDoneCb(std::function<void(void)> onAsyncDoneCb) {
    priv_->onAsyncDone = onAsyncDoneCb;
}

void MediaPlayer::SetOnEndOfStreamCb(std::function<void(void)> onEndOfStreamCb) {
    priv_->onEndOfStream = onEndOfStreamCb;
}

void MediaPlayer::SetOnStateChangedCb(std::function<void(State new_state)> onStateChangedCb) {
    priv_->onStateChanged = onStateChangedCb;
}

void MediaPlayer::SetOnMetadataChangedCb(std::function<void(void)> onMetadataChangedCb) {
    priv_->onMetadataChanged = onMetadataChangedCb;
}

void MediaPlayer::SetNextCb(std::function<void(void)> onNextCb) {
    priv_->onNext = onNextCb;
}

void MediaPlayer::SetPreviousCb(std::function<void(void)> onPreviousCb) {
    priv_->onPrevious = onPreviousCb;
}

void MediaPlayer::SetLoopModeChangeCb(std::function<void(LoopMode status)> onLoopModeChangeCb) {
    priv_->onLoopModeChange = onLoopModeChangeCb;
}

void MediaPlayer::SetShuffleStatusChangeCb(std::function<void(bool)> onShuffleStatusChangeCb) {
    priv_->onShuffleStatusChange = onShuffleStatusChangeCb;
}

void MediaPlayer::SetBufferingCb(std::function<void(unsigned int buffering_percent)> onBufferingCb) {
    priv_->onBuffering = onBufferingCb;
}

void MediaPlayer::SetOnMuteUpdatedCb(std::function<void(bool mute_state)> onMuteUpdatedCb) {
    priv_->onMuteUpdated = onMuteUpdatedCb;
}

void MediaPlayer::SetOnVolumeUpdatedCb(std::function<void(double volume)> onVolumeUpdatedCb) {
    priv_->onVolumeUpdated = onVolumeUpdatedCb;
}

}  // namespace adk
