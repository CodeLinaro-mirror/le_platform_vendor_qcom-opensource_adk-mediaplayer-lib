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

#include <gst/gst.h>

#include <condition_variable>
#include <mutex>
#include <thread>

#include <adk/mediaplayer.h>

namespace adk {

struct MediaPlayerPrivate {
    GstPipeline *pipeline;

    std::thread thread;
    std::mutex mutex;
    std::condition_variable cond;

    GMainLoop *main_loop;
    GMainContext *thread_main_context;

    std::function<void(MediaPlayer::ErrorType error_type, std::string error_msg, std::string debug_msg)> onError;
    std::function<void(void)> onAsyncDone;
    std::function<void(void)> onEndOfStream;
    std::function<void(MediaPlayer::State new_state)> onStateChanged;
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
            if (priv->onAsyncDone)
                priv->onAsyncDone();
            break;
        }

        case GST_MESSAGE_EOS: {
            if (priv->onEndOfStream)
                priv->onEndOfStream();
            break;
        }

        case GST_MESSAGE_STATE_CHANGED: {
            if (GST_MESSAGE_SRC(msg) == GST_OBJECT(priv->pipeline)) {
                GstState new_state, pending_state;
                gst_message_parse_state_changed(msg, NULL, &new_state, &pending_state);

                if (priv->onStateChanged) {
                    // pipeline doesn't send send GST_MESSAGE_STATE_CHANGED when changing to NULL from READY
                    // So, we need to tackle that case explicitly.
                    if (pending_state == GST_STATE_NULL) {
                        priv->onStateChanged(StateToEnum(pending_state));
                    }

                    if ((pending_state == GST_STATE_VOID_PENDING) && (new_state != GST_STATE_READY)) {
                        priv->onStateChanged(StateToEnum(new_state));
                    }
                }
            }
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
    // Wake up create() now that the mainloop is running
    priv->cond.notify_one();

    return FALSE;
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

std::unique_ptr<MediaPlayer> MediaPlayer::create(StreamType type) {
    std::unique_ptr<MediaPlayer> player(new MediaPlayer());

    // Technically this needs to be called just once, but repeated calls will
    // have no effect
    if (!gst_init_check(0, NULL, NULL))
        return nullptr;

    // Creating pipeline with playbin
    player->priv_->pipeline = GST_PIPELINE(gst_element_factory_make("playbin", "player"));

    auto *pulse_sink = gst_element_factory_make("pulsesink", "audiosink");

    auto *props = gst_structure_new("property",
        "media.role", G_TYPE_STRING, enum_to_string(type),
        NULL);
    g_object_set(pulse_sink, "stream-properties", props, NULL);
    g_object_set(player->priv_->pipeline, "audio-sink", pulse_sink, NULL);
    gst_structure_free(props);

    player->priv_->thread_main_context = g_main_context_new();
    player->priv_->main_loop = g_main_loop_new(player->priv_->thread_main_context, FALSE);

    std::unique_lock<std::mutex> lock(player->priv_->mutex);

    // Start up a thread for receiving callbacks from the pipeline's bus
    player->priv_->thread = std::thread(MainloopThread, player->priv_);

    // Wait until the thread is actually created
    player->priv_->cond.wait(lock);

    if (player->priv_->pipeline) {
        return player;
    } else {
        return nullptr;
    }
}

MediaPlayer::~MediaPlayer() {
    g_main_loop_quit(priv_->main_loop);

    // Wait until the thread has actually shut down
    priv_->thread.join();

    g_main_loop_unref(priv_->main_loop);
    g_main_context_unref(priv_->thread_main_context);

    if (priv_->pipeline) {
        gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_NULL);
        gst_object_unref(GST_OBJECT(priv_->pipeline));
    }
}

bool MediaPlayer::SetUri(std::string uri) {
    if (!gst_uri_is_valid(uri.c_str()))
        return false;

    auto ret = gst_element_set_state(GST_ELEMENT(priv_->pipeline), GST_STATE_READY);

    if (ret == GST_STATE_CHANGE_SUCCESS) {
        g_object_set(priv_->pipeline, "uri", uri.c_str(), NULL);
        return true;
    }

    return false;
}

static MediaPlayer::Result GstToMediaPlayerResult(GstStateChangeReturn ret) {
    auto res = MediaPlayer::Failure;

    switch (ret) {
        case GST_STATE_CHANGE_SUCCESS: {
            res = MediaPlayer::Success;
            break;
        }

        case GST_STATE_CHANGE_ASYNC: {
            res = MediaPlayer::Async;
            break;
        }

        case GST_STATE_CHANGE_FAILURE: {
            res = MediaPlayer::Failure;
            break;
        }

        case GST_STATE_CHANGE_NO_PREROLL: {
            res = MediaPlayer::Success;
            break;
        }
    }

    return res;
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

MediaPlayer::Result MediaPlayer::Seek(std::chrono::nanoseconds position) {
    auto start = position.count();

    if (position <= GetDuration()) {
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

}  // namespace adk
