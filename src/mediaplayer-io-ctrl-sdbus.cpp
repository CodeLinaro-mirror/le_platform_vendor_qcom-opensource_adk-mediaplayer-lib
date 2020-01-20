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

#include <adk/mediaplayer.h>
#include "mediaplayer-private.h"

namespace adk {

static int method_next(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->Next();

    return sd_bus_reply_method_return(m, NULL);
}

static int method_previous(sd_bus_message *m, void *userdata G_GNUC_UNUSED, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->Previous();

    return sd_bus_reply_method_return(m, NULL);
}

static int method_play(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    if (!priv->PlayCb()) {
        MediaPlayer::Result res = priv->Play();

        if (res == MediaPlayer::Result::Failure) {
            return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_pause(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    if (!priv->PauseCb()) {
        MediaPlayer::Result res = priv->Pause();

        if (res == MediaPlayer::Result::Failure) {
            return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_play_pause(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    if (priv->GetState() == MediaPlayer::State::Playing) {
        if (!priv->PauseCb()) {
            MediaPlayer::Result res = priv->Pause();

            if (res == MediaPlayer::Result::Failure)
                return -1;
        }
    } else {
        if (!priv->PlayCb()) {
            MediaPlayer::Result res = priv->Play();

            if (res == MediaPlayer::Result::Failure)
                return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_stop(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    if (!priv->StopCb()) {
        MediaPlayer::Result res = priv->Stop();

        if (res == MediaPlayer::Result::Failure) {
            return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_open_uri(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    const char *uri;

    int r = sd_bus_message_read(m, "s", &uri);
    if (r < 0) {
        return r;
    }

    if (priv->SetSource(uri) == false) {
        return -1;
    }

    if (priv->Play() == MediaPlayer::Result::Failure) {
        return -1;
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_seek(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    int64_t t;
    std::chrono::nanoseconds time;

    int r = sd_bus_message_read(m, "x", &t);
    if (r < 0) {
        return r;
    }

    time = priv->GetPosition() + std::chrono::microseconds(t);

    // when seeked time is within duration
    if (time <= priv->GetDuration() && time >= std::chrono::nanoseconds(0)) {
        if (priv->Seek(time) == MediaPlayer::Result::Failure) {
            return -1;
        }
    }

    // when seeked time is beyond duration
    if (time > priv->GetDuration()) {
        priv->Next();
    }

    // when seeked time is before duration
    if (time < std::chrono::nanoseconds(0)) {
        if (priv->Seek(std::chrono::nanoseconds(0)) == MediaPlayer::Result::Failure) {
            return -1;
        }
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int method_set_position(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    int64_t t;
    std::chrono::nanoseconds time;
    char *track_id;

    int r = sd_bus_message_read(m, "ox", &track_id, &t);
    if (r < 0) {
        return r;
    }

    time = std::chrono::microseconds(t);

    if (time <= priv->GetDuration() && time >= std::chrono::nanoseconds(0) && strcmp(track_id, "/org/mpris/MediaPlayer2/Track/0") == 0) {
        if (priv->Seek(time) == MediaPlayer::Result::Failure) {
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
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    const char *state;

    switch (priv->GetState()) {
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
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    const char *loop_status;

    switch (priv->GetLoopMode()) {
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
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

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

    priv->SetLoopMode(loop);

    return r;
}

static int property_get_rate(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    auto rate = priv->GetPlaybackRate();
    return sd_bus_message_append(reply, "d", rate);
}

static int property_set_rate(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    double rate;
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    int r = sd_bus_message_read(reply, "d", &rate);
    if (r < 0) {
        return r;
    }

    priv->SetRateRequest(rate);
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
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "b", priv->GetShuffleStatus());
}

static int property_set_shuffle(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    int shuffle;

    int r = sd_bus_message_read(reply, "b", &shuffle);
    if (r < 0) {
        return r;
    }

    bool shuffle_status = shuffle ? true : false;
    priv->SetShuffleStatus(shuffle_status);

    return r;
}

static int property_get_metadata(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    const char *tag, *value;

    std::map<MediaPlayer::Tag, std::string> m = priv->GetMetadata();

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
                tag = "xesam:audioBitrate";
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

        if (strcmp(tag, "xesam:album") == 0 || strcmp(tag, "xesam:title") == 0 || strcmp(tag, "xesam:url") == 0 || strcmp(tag, "mpris:artUrl") == 0 || strcmp(tag, "adk:SampleFormat") == 0 || strcmp(tag, "xesam:audioChannels") == 0) {
            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "s");
            if (r < 0)
                return r;

            r = sd_bus_message_append_basic(reply, 's', value);
            if (r < 0)
                return r;

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;
        } else if (strcmp(tag, "mpris:length") == 0) {
            int64_t tmp;

            sscanf(value, "%ld", &tmp);

            tmp = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::nanoseconds(tmp)).count();

            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "x");
            if (r < 0)
                return r;

            r = sd_bus_message_append(reply, "x", tmp);
            if (r < 0)
                return r;

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;
        } else if (strcmp(tag, "xesam:audioBitrate") == 0) {
            int32_t tmp;

            sscanf(value, "%d", &tmp);

            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "i");
            if (r < 0)
                return r;

            r = sd_bus_message_append(reply, "i", tmp);
            if (r < 0)
                return r;

            r = sd_bus_message_close_container(reply);
            if (r < 0)
                return r;
        } else if (strcmp(tag, "xesam:audioSampleRate") == 0) {
            double tmp;

            sscanf(value, "%lf", &tmp);

            r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "d");
            if (r < 0)
                return r;

            r = sd_bus_message_append(reply, "d", tmp);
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

    r = sd_bus_message_open_container(reply, SD_BUS_TYPE_VARIANT, "o");
    if (r < 0)
        return r;

    r = sd_bus_message_append_basic(reply, 'o', "/org/mpris/MediaPlayer2/Track/0");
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

static int property_get_volume(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    auto volume = priv->GetVolume();

    return sd_bus_message_append(reply, "d", volume);
}

static int property_set_volume(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    double volume;

    int r = sd_bus_message_read(reply, "d", &volume);
    if (r < 0) {
        return r;
    }

    if (!priv->SetVolume(volume))
        return -1;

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
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    auto position = std::chrono::duration_cast<std::chrono::microseconds>(priv->GetPosition());

    return sd_bus_message_append(reply, "x", position.count());
}

static int property_get_minimum_rate(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    auto rate = priv->GetMinPlaybackRate();

    return sd_bus_message_append(reply, "d", rate);
}

static int property_get_maximum_rate(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    auto rate = priv->GetMaxPlaybackRate();
    return sd_bus_message_append(reply, "d", rate);
}

static int property_get_can_go_next(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "b", priv->CanGoNext());
}

static int property_get_can_go_previous(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "b", priv->CanGoPrevious());
}

static int property_get_can_play(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    return sd_bus_message_append(reply, "b", true);
}

static int property_get_can_pause(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    return sd_bus_message_append(reply, "b", true);
}

static int property_get_can_seek(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);
    bool value;

    if (priv->GetStreamType() == MediaPlayer::StreamType::ControlOnly)
        value = false;
    else
        value = priv->IsSeekable();

    return sd_bus_message_append(reply, "b", value);
}

static int property_get_can_control(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata G_GNUC_UNUSED,
    sd_bus_error *error G_GNUC_UNUSED) {
    return sd_bus_message_append(reply, "b", true);
}

static int property_get_can_loop(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "b", priv->CanLoop());
}

static int property_get_can_shuffle(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "b", priv->CanShuffle());
}

static int property_get_gst_pipeline_delay(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "t", priv->GetGSTPipelineDelay());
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
    SD_BUS_SIGNAL("Seeked", "x", 0),
    SD_BUS_PROPERTY("PlaybackStatus", "s", property_get_playback_status, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("LoopStatus", "s", property_get_loop_status, property_set_loop_status, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Rate", "d", property_get_rate, property_set_rate, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Shuffle", "b", property_get_shuffle, property_set_shuffle, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("Metadata", "a{sv}", property_get_metadata, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Volume", "d", property_get_volume, property_set_volume, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("Position", "x", property_get_position, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("MinimumRate", "d", property_get_minimum_rate, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("MaximumRate", "d", property_get_maximum_rate, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanGoNext", "b", property_get_can_go_next, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanGoPrevious", "b", property_get_can_go_previous, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanPlay", "b", property_get_can_play, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanPause", "b", property_get_can_pause, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanSeek", "b", property_get_can_seek, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanControl", "b", property_get_can_control, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanLoop", "b", property_get_can_loop, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanShuffle", "b", property_get_can_shuffle, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("GSTPipelineDelay", "t", property_get_gst_pipeline_delay, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_VTABLE_END};

static int control_only_method_next(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->Next();

    return sd_bus_reply_method_return(m, NULL);
}

static int control_only_method_previous(sd_bus_message *m, void *userdata G_GNUC_UNUSED, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->Previous();

    return sd_bus_reply_method_return(m, NULL);
}

static int control_only_method_play(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->ControlOnlyStateChanged(MediaPlayer::State::Playing);

    return sd_bus_reply_method_return(m, NULL);
}

static int control_only_method_pause(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->ControlOnlyStateChanged(MediaPlayer::State::Paused);

    return sd_bus_reply_method_return(m, NULL);
}

static int control_only_method_play_pause(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    if (priv->GetState() == MediaPlayer::State::Playing) {
        priv->ControlOnlyStateChanged(MediaPlayer::State::Paused);
    } else {
        priv->ControlOnlyStateChanged(MediaPlayer::State::Playing);
    }

    return sd_bus_reply_method_return(m, NULL);
}

static int control_only_method_stop(sd_bus_message *m, void *userdata, sd_bus_error *ret_error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    priv->ControlOnlyStateChanged(MediaPlayer::State::Stopped);

    return sd_bus_reply_method_return(m, NULL);
}

// The vtable of our little object, implements the org.mpris.MediaPlayer2 interface
static const sd_bus_vtable control_only_root_mediaplayer_vtable[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_VTABLE_END};

// The vtable of our little object, implements the org.mpris.MediaPlayer2.Player interface
static const sd_bus_vtable control_only_mediaplayer_vtable[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("Next", NULL, NULL, control_only_method_next, 0),
    SD_BUS_METHOD("Previous", NULL, NULL, control_only_method_previous, 0),
    SD_BUS_METHOD("Play", NULL, NULL, control_only_method_play, 0),
    SD_BUS_METHOD("Pause", NULL, NULL, control_only_method_pause, 0),
    SD_BUS_METHOD("PlayPause", NULL, NULL, control_only_method_play_pause, 0),
    SD_BUS_METHOD("Stop", NULL, NULL, control_only_method_stop, 0),
    SD_BUS_SIGNAL("Seeked", "x", 0),
    SD_BUS_PROPERTY("PlaybackStatus", "s", property_get_playback_status, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("LoopStatus", "s", property_get_loop_status, property_set_loop_status, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Rate", "d", property_get_rate, property_set_rate, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Shuffle", "b", property_get_shuffle, property_set_shuffle, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("Metadata", "a{sv}", property_get_metadata, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_WRITABLE_PROPERTY("Volume", "d", property_get_volume, property_set_volume, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("Position", "x", property_get_position, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("MinimumRate", "d", property_get_minimum_rate, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("MaximumRate", "d", property_get_maximum_rate, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanGoNext", "b", property_get_can_go_next, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanGoPrevious", "b", property_get_can_go_previous, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanPlay", "b", property_get_can_play, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanPause", "b", property_get_can_pause, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanSeek", "b", property_get_can_seek, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanControl", "b", property_get_can_control, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanLoop", "b", property_get_can_loop, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("CanShuffle", "b", property_get_can_shuffle, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("GSTPipelineDelay", "t", property_get_gst_pipeline_delay, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_VTABLE_END};

void MediaPlayerPrivate::MPRISInit() {
    int res;

    do {
        if (d_bus) {
            res = sd_bus_add_object_vtable(d_bus,
                &slot,
                "/org/mpris/MediaPlayer2",  // object path
                "org.mpris.MediaPlayer2",   // interface name
                (stream_type == MediaPlayer::StreamType::ControlOnly) ? control_only_root_mediaplayer_vtable : root_mediaplayer_vtable,
                NULL);

            if (res < 0) {
                break;
            }

            res = sd_bus_add_object_vtable(d_bus,
                &player_slot,
                "/org/mpris/MediaPlayer2",        // object path
                "org.mpris.MediaPlayer2.Player",  // interface name
                (stream_type == MediaPlayer::StreamType::ControlOnly) ? control_only_mediaplayer_vtable : mediaplayer_vtable,
                this);

            if (res < 0) {
                break;
            }
        }
    } while (false);

    if (res < 0) {
        if (slot) {
            sd_bus_slot_unref(slot);
            slot = NULL;
        }

        if (player_slot) {
            sd_bus_slot_unref(player_slot);
            player_slot = NULL;
        }
    }

    return;
}

int MediaPlayerPrivate::PropertiesChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const char *iface_name;
    int r = sd_bus_message_read_basic(m, 's', &iface_name);

    if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMGlobalControllerIface)) {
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
                if (r <= 0)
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
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMDapIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kDap, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMSoundxIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kSoundx, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMMcdynamicsIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kMcdynamics, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMEffectsControllerIface)) {
        return priv->HandleEffectsPropertyUpdate(m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMDeviceControllerIface)) {
        int r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "{sv}");
        if (r < 0) {
            return r;
        }
        for (;;) {
            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_DICT_ENTRY, "sv");
            if (r <= 0) {
                break;
            }
            char *key;
            sd_bus_message_read_basic(m, SD_BUS_TYPE_STRING, &key);
            if (std::string(key) == "PADelay") {
                uint64_t value;
                r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "t");
                if (r < 0) {
                    // exit dict container
                    sd_bus_message_exit_container(m);
                    break;
                }
                r = sd_bus_message_read_basic(m, SD_BUS_TYPE_UINT64, &value);
                priv->delay_fields.pa_delay = value;
                if (priv->onTotalPipelineDelayChange) {
                    priv->onTotalPipelineDelayChange(priv->GetTotalDelay());
                }
                // exit variant container
                sd_bus_message_exit_container(m);
            }
            // exit dict container
            sd_bus_message_exit_container(m);
        }
        // exit array container
        sd_bus_message_exit_container(m);
        if (r < 0) {
            return r;
        }
    }

    return 1;
}

int MediaPlayerPrivate::HandleEffectsPropertyUpdate(sd_bus_message *m) {
    int r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "{sv}");
    if (r < 0) {
        return r;
    }
    for (;;) {
        r = sd_bus_message_enter_container(m, SD_BUS_TYPE_DICT_ENTRY, "sv");
        if (r <= 0) {
            break;
        }
        char* key;
        sd_bus_message_read_basic(m, 's', &key);
        if (std::string(key) == "SupportedEffects") {
            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "a{s(sb)}");
            if (r < 0) {
                // exit dict container and exit the loop
                sd_bus_message_exit_container(m);
                break;
            }
            std::unordered_map<std::string, bool> effects = ParseSupportedEffects(m);
            for (auto &it : effects) {
                UpdatePPElementStatus(it.first, it.second);
            }
            // exit variant container
            sd_bus_message_exit_container(m);
        }
        // exit dict container
        sd_bus_message_exit_container(m);
    }
    // exit array container
    sd_bus_message_exit_container(m);
    return r;
}

std::unordered_map<std::string, bool> MediaPlayerPrivate::ParseSupportedEffects(sd_bus_message *m) {
    int r;
    std::unordered_map<std::string, bool> effects_status;
    r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "{s(sb)}");
    if (r < 0) {
        return effects_status;
    }
    for (;;) {
        r = sd_bus_message_enter_container(m, SD_BUS_TYPE_DICT_ENTRY, "s(sb)");
        if (r <= 0) {
            break;
        }
        char *uuid;
        sd_bus_message_read_basic(m, 's', &uuid);
        r = sd_bus_message_enter_container(m, SD_BUS_TYPE_STRUCT, "sb");
        if (r < 0) {
            // exit dict container
            sd_bus_message_exit_container(m);
            break;
        }
        char *name;
        uint32_t status;
        sd_bus_message_read(m, "sb", &name, &status);
        if (effects_uuid_map.find(std::string(uuid)) != effects_uuid_map.end()) {
            effects_status.emplace(effects_uuid_map[uuid], static_cast<bool>(status));
        }
        // exit struct container
        sd_bus_message_exit_container(m);
        // exit dict container
        sd_bus_message_exit_container(m);
    }
    // exit array container
    sd_bus_message_exit_container(m);
    return effects_status;
}

int MediaPlayerPrivate::HandlePropertyUpdateOnGstElement(std::string elem_name, sd_bus_message *m) {
    int r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "{sv}");
    if (r < 0) {
        return r;
    }
    for (;;) {
        r = sd_bus_message_enter_container(m, SD_BUS_TYPE_DICT_ENTRY, "sv");
        if (r <= 0) {
            break;
        }
        char *key;
        r = sd_bus_message_read_basic(m, 's', &key);

        const char *contents = NULL;
        char type;
        r = sd_bus_message_peek_type(m, &type, &contents);
        if (r < 0) {
            sd_bus_message_exit_container(m);
            break;
        }
        r = sd_bus_message_enter_container(m, type, contents);
        if (r < 0) {
            sd_bus_message_exit_container(m);
            break;
        }
        r = sd_bus_message_peek_type(m, &type, &contents);
        switch (type) {
            case SD_BUS_TYPE_INT32:
                int32_t val_int32;
                r = sd_bus_message_read_basic(m, 'i', &val_int32);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_int32);
                break;
            case SD_BUS_TYPE_UINT32:
                uint32_t val_uint32;
                r = sd_bus_message_read_basic(m, 'u', &val_uint32);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_uint32);
                break;
            case SD_BUS_TYPE_INT64:
                int64_t val_int64;
                r = sd_bus_message_read_basic(m, 'x', &val_int64);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_int64);
                break;
            case SD_BUS_TYPE_UINT64:
                uint64_t val_uint64;
                r = sd_bus_message_read_basic(m, 't', &val_uint64);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_uint64);
                break;
            case SD_BUS_TYPE_STRING:
                char* val_str;
                r = sd_bus_message_read_basic(m, 's', &val_str);
                UpdateGstElemPropertyStr(elem_name, std::string(key), val_str);
                break;
            case SD_BUS_TYPE_DOUBLE:
                double val_double;
                r = sd_bus_message_read_basic(m, 'd', &val_double);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_double);
                break;
            case SD_BUS_TYPE_BOOLEAN:
                uint32_t val_bool;
                r = sd_bus_message_read_basic(m, 'b', &val_bool);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_bool);
                break;
            case SD_BUS_TYPE_BYTE:
                uint8_t val_uint8;
                r = sd_bus_message_read_basic(m, 'y', &val_uint8);
                UpdateGstElemPropertyInt(elem_name, std::string(key), val_uint8);
                break;
            default:
                // skip all messages of range type
                std::string full_type = std::string(1, type) + std::string(contents);
                r = sd_bus_message_skip(m, full_type.c_str());
                break;
        }
        // exit variant
        sd_bus_message_exit_container(m);
        // exit dict entry
        sd_bus_message_exit_container(m);
    }
    // exit array
    sd_bus_message_exit_container(m);
    return r;
}

std::vector<std::string> MediaPlayerPrivate::GetEnabledPPElementsList() {
    std::vector<std::string> enabled_effects;
    if (d_bus) {
        int r;
        sd_bus_message *reply;
        sd_bus_error *err = nullptr;
        {
            std::lock_guard<std::mutex> bus_lock(dbus_mutex);
            r = sd_bus_call_method(d_bus,
                adk::mediaplayerlib::kAMServiceName,
                adk::mediaplayerlib::kAMEffectsControllerObjPath,
                adk::mediaplayerlib::kDbusPropIface,
                "Get",
                err,
                &reply,
                "ss",
                adk::mediaplayerlib::kAMEffectsControllerIface,
                "SupportedEffects");
            if (!err) {
                std::string signature = std::string(sd_bus_message_get_signature(reply, true));
                if (!signature.empty()) {
                    r = sd_bus_message_enter_container(reply, SD_BUS_TYPE_VARIANT, "a{s(sb)}");
                    if (r < 0) {
                        return enabled_effects;
                    }
                    std::unordered_map<std::string, bool> effects = ParseSupportedEffects(reply);
                    for (auto &it : effects) {
                        if (it.second) {
                            enabled_effects.emplace_back(it.first);
                        }
                    }
                    // exit variant container
                    sd_bus_message_exit_container(reply);
                }
            }
        }
    }
    return enabled_effects;
}

void MediaPlayerPrivate::InitPPElementWithSystemValue(std::string elem_name) {
    if (d_bus) {
        if (pp_elem_dbus_params_map.find(elem_name) != pp_elem_dbus_params_map.end()) {
            auto params = pp_elem_dbus_params_map[elem_name];
            std::string obj_path = std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath)+"/";
            obj_path += std::get<0>(params);
            sd_bus_call_method_async(d_bus,
                nullptr,
                adk::mediaplayerlib::kAMServiceName,
                obj_path.c_str(),
                adk::mediaplayerlib::kDbusPropIface,
                "GetAll",
                std::get<2>(params),
                this,
                "s",
                std::get<1>(params).c_str());
        }
    }
}

int MediaPlayerPrivate::DapGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kDap, m);
}

int MediaPlayerPrivate::SoundxGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kSoundx, m);
}

int MediaPlayerPrivate::McdynamicsGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kMcdynamics, m);
}

int MediaPlayerPrivate::DBusInit() {
    int res;
    std::string rule("type='signal',sender='com.qualcomm.qti.adk.audiomanager',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'");

    effects_uuid_map = {
        {adk::mediaplayerlib::kDapUuid, adk::mediaplayerlib::kDap},
        {adk::mediaplayerlib::kSoundxUuid, adk::mediaplayerlib::kSoundx},
        {adk::mediaplayerlib::kMcdynamicsUuid, adk::mediaplayerlib::kMcdynamics}
    };

    pp_elem_dbus_params_map = {
        {adk::mediaplayerlib::kDap,
            std::make_tuple(adk::mediaplayerlib::kDapUuid, adk::mediaplayerlib::kAMDapIface, &MediaPlayerPrivate::DapGetAllCb)},
        {adk::mediaplayerlib::kSoundx,
            std::make_tuple(adk::mediaplayerlib::kSoundxUuid, adk::mediaplayerlib::kAMSoundxIface, &MediaPlayerPrivate::SoundxGetAllCb)},
        {adk::mediaplayerlib::kMcdynamics,
            std::make_tuple(adk::mediaplayerlib::kMcdynamicsUuid, adk::mediaplayerlib::kAMMcdynamicsIface, &MediaPlayerPrivate::McdynamicsGetAllCb)}
    };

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

    if ((stream_type == MediaPlayer::StreamType::Music) || (stream_type == MediaPlayer::StreamType::ControlOnly)) {
        MPRISInit();
    }

    return res;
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

gboolean MediaPlayerPrivate::ProcessDBusRequest(gint fd G_GNUC_UNUSED, GIOCondition cond G_GNUC_UNUSED, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    int r;
    {
        std::lock_guard<std::mutex> bus_lock(priv->dbus_mutex);
        // Process requests
        r = sd_bus_process(priv->d_bus, NULL);
    }

    if (r < 0 && priv->onError) {
        priv->onError(MediaPlayer::ErrorType::GENERAL, strerror(-r), {});
    }

    return TRUE;
}

void MediaPlayerPrivate::EmitSeekedSignal(int64_t value) {
    if (d_bus && player_slot) {
        sd_bus_emit_signal(d_bus, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player",
            "Seeked", "x", value);
    }
}

void MediaPlayerPrivate::EmitPropertyChangeSignal(std::string property) {
    if (d_bus && player_slot) {
        sd_bus_emit_properties_changed(d_bus, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", property.c_str(), NULL);
    }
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
    /** Checks if value is within boundaries i.e. (0-1). */
    value = (value < 0.0) ? 0.0 : (value > 1.0) ? 1.0 : value;

    int ret = 0;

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

}  // namespace adk
