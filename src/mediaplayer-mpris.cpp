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
}  // namespace adk
