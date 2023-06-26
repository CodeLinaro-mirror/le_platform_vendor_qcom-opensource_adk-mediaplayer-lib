/*
 * Copyright (c) 2018-2021, The Linux Foundation. All rights reserved.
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
 *
 * Changes from Qualcomm Innovation Center are provided under the following license:
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted (subject to the limitations in the
 * disclaimer below) provided that the following conditions are met:
 *
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 *  * Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided
 *    with the distribution.
 *
 *  * Neither the name of Qualcomm Innovation Center, Inc. nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * NO EXPRESS OR IMPLIED LICENSES TO ANY PARTY'S PATENT RIGHTS ARE
 * GRANTED BY THIS LICENSE. THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT
 * HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
 * IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#include <adk/mediaplayer.h>
#ifdef MELOD_DOLBY_PP_PLUGINS
#include <melod/bass_management_calibration_api.h>
#include <melod/meloD_matrix_calibration_api.h>
#include <melod/meloD_multiband_drc_calibration_api.h>
#include <melod/melod_around_calibration_api.h>
#endif
#include "mediaplayer-private.h"

#define LOGTAG "MEDIAPLAYER_IO_CTRL_SDBUS "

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

    if (!priv->PlayPauseCb()) {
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

static int property_get_ttp_offset(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "(tt)", priv->GetTTPOffset(), priv->GetTotalDelay());
}

static int property_get_drift_value(
    sd_bus *bus G_GNUC_UNUSED,
    const char *path G_GNUC_UNUSED,
    const char *interface G_GNUC_UNUSED,
    const char *property G_GNUC_UNUSED,
    sd_bus_message *reply,
    void *userdata,
    sd_bus_error *error G_GNUC_UNUSED) {
    MediaPlayerPrivate *priv = static_cast<MediaPlayerPrivate *>(userdata);

    return sd_bus_message_append(reply, "d", priv->GetDrift());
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
    SD_BUS_PROPERTY("TTPOffset", "(tt)", property_get_ttp_offset, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_PROPERTY("drift", "d", property_get_drift_value, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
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
    SD_BUS_PROPERTY("TTPOffset", "(tt)", property_get_ttp_offset, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
    SD_BUS_VTABLE_END};

void MediaPlayerPrivate::MPRISInit() {
    int res = 0;

    do {
        if (d_bus) {
            res = sd_bus_add_object_vtable(d_bus,
                &slot,
                "/org/mpris/MediaPlayer2",  // object path
                "org.mpris.MediaPlayer2",   // interface name
                (stream_type_ == MediaPlayer::StreamType::ControlOnly) ? control_only_root_mediaplayer_vtable : root_mediaplayer_vtable,
                NULL);

            if (res < 0) {
                ADK_LOG_ERROR(LOGTAG " %s failed to add vtable for mpl2 - %s",__func__, strerror(-res));
                break;
            }

            res = sd_bus_add_object_vtable(d_bus,
                &player_slot,
                "/org/mpris/MediaPlayer2",        // object path
                "org.mpris.MediaPlayer2.Player",  // interface name
                (stream_type_ == MediaPlayer::StreamType::ControlOnly) ? control_only_mediaplayer_vtable : mediaplayer_vtable,
                this);

            if (res < 0) {
                ADK_LOG_ERROR(LOGTAG " %s failed to add vtable for mpl2.player - %s",__func__, strerror(-res));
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

void MediaPlayerPrivate::RemovePlayerFromList(std::string unique_name) {
    const auto &iter = player_list_.find(unique_name);
    if (iter != std::end(player_list_)) {
        player_list_.erase(iter);
    }
    if( unique_name.compare(active_player_) == 0) {
        active_player_ = "";
    }
}

void MediaPlayerPrivate::UpdatePlayerList(std::string old_owner, std::string name) {
    ADK_LOG_DEBUG(LOGTAG "%s, old_owner: %s name %s", __func__,old_owner.c_str(), name.c_str());
    player_list_[old_owner] = name;
}

void MediaPlayerPrivate::CurrentPlayers() {
    ADK_LOG_DEBUG("%s, " LOGTAG "%s Current player list is:", app_name_.c_str(), __func__);
    for (auto iter = player_list_.begin(); iter != player_list_.end(); ++iter) {
        ADK_LOG_DEBUG("%s, "LOGTAG " owner: %s, name: %s", app_name_.c_str(),
            iter->first.c_str(), iter->second.c_str());
    }

}

int MediaPlayerPrivate::NameOwnerChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED) {
    //ADK_LOG_DEBUG(LOGTAG "%s", __func__);
    const char *name = "", *new_owner = "", *old_owner = "";
    auto priv = (MediaPlayerPrivate *)userdata;

    int ret = sd_bus_message_read(m, "sss", &name, &new_owner, &old_owner);
    //ADK_LOG_DEBUG(LOGTAG "\nname: %s \nnew_owner: %s \nold_owner: %s\n", name, new_owner, old_owner);

    std::string mpris_name(name), refname(MPRIS_NAME);
    if (mpris_name.compare(0, 22, refname) == 0) {
        if (strlen(old_owner)) {
            ADK_LOG_INFO(LOGTAG "MPRIS player service %s Added\n", name);
            std::string player_name = name;
            // Add the service to the player list
            priv->UpdatePlayerList(old_owner,
                player_name.substr(MPRIS_PLAYER_NAME_POS_START, player_name.length() - MPRIS_PLAYER_NAME_POS_START));
            //priv->AddPlayerToList(mpris_name, true);
        } else {
            ADK_LOG_INFO(LOGTAG "MPRIS player service %s Removed\n", name);
            priv->RemovePlayerFromList(std::string(new_owner));
        }
        priv->CurrentPlayers();
    }
    return 0;
}

int MediaPlayerPrivate::MprisPropertiesChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED) {
    ADK_LOG_DEBUG(LOGTAG "%s", __func__);
    auto priv = (MediaPlayerPrivate *)userdata;

    const char *name = sd_bus_message_get_sender(m);

    std::string unique_name(name);

    //ADK_LOG_NOTICE(LOGTAG "!!!Property Changed for dbus_name = %s member = %s\n",
      //  name, sd_bus_message_get_member(m));

    const char *object;
    int r = sd_bus_message_read_basic(m, 's', &object);

    if (strcmp(object, "org.mpris.MediaPlayer2.Player") == 0) {
        const char *contents = NULL;
        char type;
        r = sd_bus_message_peek_type(m, &type, &contents);  // has to be a{sv}as

        if (SD_BUS_TYPE_ARRAY == type) {
            r = sd_bus_message_enter_container(m, type, contents);
            if (r < 0) {
                ADK_LOG_ERROR(LOGTAG "Failed to parse response message %s\n", strerror(-r));
                return 0;
            }
            for (;;) {
                r = sd_bus_message_peek_type(m, &type, &contents);  // has to be sv
                if (r < 0)
                    break;
                r = sd_bus_message_enter_container(m, type, contents);
                if (r < 0)
                    break;
                {
                    r = sd_bus_message_read_basic(m, 's', &contents);
                    if (r == 0 || r < 0)
                        break;
                    // Check if the service name matches the mpris format and add to the
                    // player list
                    std::string name(contents);
                    if (name.compare("PlaybackStatus") == 0) {
                        ADK_LOG_DEBUG(LOGTAG "Got PlaybackStatus Property %s\n", contents);
                        r = sd_bus_message_peek_type(m, &type, &contents);  // has to be variant type s
                        if (r < 0)
                            break;
                        r = sd_bus_message_enter_container(m, type, contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_read_basic(m, 's', &contents);
                        if (r < 0)
                            break;
                        auto it = priv->player_list_.find(unique_name);
                        std::string player_name;
                        if(it != priv->player_list_.end())
                            player_name = it->second;
                        std::unique_lock<std::mutex> lck(priv->mutex_playing_);
                        if (strcmp(contents, "Playing") == 0) {
                            priv->active_player_ = unique_name;
                        }
                        else if(priv->active_player_ == unique_name) {
                            priv->active_player_ = "";
                        }
                        priv->cond_playing_.notify_all();
                        ADK_LOG_DEBUG(LOGTAG "Player: %s State: %s, Active Player: <%s>",player_name.c_str(), contents,priv->active_player_.c_str());
                        r = sd_bus_message_exit_container(m);

                        if (r < 0)
                            break;
                    } else if (name.compare("Metadata") == 0) {
                        ADK_LOG_DEBUG(LOGTAG "Got Metadata Property: %s for owner %s\n", contents,unique_name.c_str());
                    } else if (name.compare("Rate") == 0) {
                        ADK_LOG_DEBUG(LOGTAG "Got %s Property change for owner %s\n", name.c_str(),unique_name.c_str());
                    } else if (name.compare("GSTPipelineDelay") == 0) {
                        ADK_LOG_DEBUG(LOGTAG "Got %s Property change for owner %s\n", name.c_str(),unique_name.c_str());

                        // update the pipeline delay of the player
                        uint64_t delay;
                        r = sd_bus_message_peek_type(m, &type, &contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_enter_container(m, type, contents);
                        if (r < 0)
                            break;
                        r = sd_bus_message_read_basic(m, 't', &delay);
                        if (r < 0)
                            break;
                        r = sd_bus_message_exit_container(m);
                    }
                    // Skip Processing of the rest of the containers data of variant
                    // type
                    r = sd_bus_message_skip(m, "v");
                }
                r = sd_bus_message_exit_container(m);
            }
            r = sd_bus_message_exit_container(m);
        }
    }
    return 0;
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

                        priv->mute_state_ = value ? true : false;

                        if (priv->onMuteUpdated)
                            priv->onMuteUpdated(priv->mute_state_);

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

                        priv->volume_ = value;

                        if (priv->onVolumeUpdated)
                            priv->onVolumeUpdated(priv->volume_);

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
        ADK_LOG_INFO("%s, " LOGTAG " received propertieschanged signal for Dap\n", priv->app_name_.c_str());
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kDap, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMSoundxIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kSoundx, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMMcdynamicsIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kMcdyn, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMNeuralXIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kNeuralX, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMAudioSphereIface)) {
        ADK_LOG_INFO("%s, " LOGTAG " received propertieschanged signal for AudioSphere\n", priv->app_name_.c_str());
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kAudioSphere, m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMEffectsControllerIface)) {
        return priv->HandleEffectsPropertyUpdate(m);
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMDeviceControllerIface)) {
        bool update_ttpoffset = false;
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
                if (priv->delay_fields.pa_delay != value) {
                    priv->delay_fields.pa_delay = value;
                    ADK_LOG_INFO("%s, " LOGTAG " Properties changed; PADelay: %"PRIu64, priv->app_name_.c_str(), priv->delay_fields.pa_delay);
                    update_ttpoffset = true;
                }
                // exit variant container
                sd_bus_message_exit_container(m);
            }
            else if (std::string(key) == "UserLatency") {
                uint64_t value;
                r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "t");
                if (r < 0) {
                    // exit dict container
                    sd_bus_message_exit_container(m);
                    break;
                }
                r = sd_bus_message_read_basic(m, SD_BUS_TYPE_UINT64, &value);
                if (priv->delay_fields.user_latency != value) {
                    priv->delay_fields.user_latency = value;
                    ADK_LOG_INFO("%s, " LOGTAG " Properties changed; UserLatency: %"PRIu64, priv->app_name_.c_str(), priv->delay_fields.user_latency);
                    update_ttpoffset = true;
                }
                // exit variant container
                sd_bus_message_exit_container(m);
            }
            // exit dict container
            sd_bus_message_exit_container(m);
        }
        if (update_ttpoffset && priv->enable_ttpoffset_computation_) {
            uint64_t ttp_offset = priv->ComputeTTPOffset(priv->GetTotalDelay(), false);
        }
        // exit array container
        sd_bus_message_exit_container(m);
        if (r < 0) {
            return r;
        }
    } else if (std::string(iface_name) == std::string(adk::mediaplayerlib::kAMMelodIface)) {
        return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kMelodBin, m);
    }
    return 0;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::BMHelper(std::string key, void *value_p, bool update_from_audio_manager) {
    if (!melod_bassmanagement_ || key.empty() || !value_p) {
        ADK_LOG_ERROR(LOGTAG
            "%s :: Line %d, melod_bassmanagement is null \n"
            "or key is null \n or value is null\n",
            __func__, __LINE__);
        return;
    }
    ADK_LOG_INFO(LOGTAG " %s :: Line %d, key %s ", __func__, __LINE__, key.c_str());
    if (key.compare("enable") == 0) {
        bmgt_par_enable_t payload;
        payload.enable = *static_cast<uint16_t *>(value_p);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload.enable);
        ADK_LOG_INFO(LOGTAG " value %d \n", payload.enable);
        g_object_set(
            G_OBJECT(melod_bassmanagement_), "enable", &payload, NULL);
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.enable = *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG " %s, am_melod_props_.bass_management.enable updated to : %d",
                __func__, am_melod_props_.bass_management.enable);
        }
    } else if (key.compare("sub_woofer_out") == 0) {
        bmgt_par_auto_setup_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "auto-setup", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            if (*static_cast<bool *>(value_p)) {
                payload_ptr->bass_lfe_output =
                    BMGT_BASS_AND_LFE_TO_LARGE_AND_SUB;
            } else {
                payload_ptr->bass_lfe_output = BMGT_BASS_AND_LFE_TO_LARGE;
            }
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->bass_lfe_output);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->bass_lfe_output);
            g_object_set(G_OBJECT(melod_bassmanagement_), "auto-setup",
                payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.sub_woofer_out = *static_cast<bool *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.sub_woofer_out updated to  %d",
                __func__, am_melod_props_.bass_management.sub_woofer_out);
        }
    } else if (key.find("surr_") != std::string::npos) {
        bmgt_par_ch_spkr_map_t *spkr_map = NULL;
        bmgt_config_t *config = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "bmgt-config", &config, NULL);
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "ch-spkr-map", &spkr_map, NULL);
        g_print("\n");
        if (!config || !spkr_map) {
            g_printerr("Line: %d :: %s, config or spkr_map is null \n", __LINE__, __func__);
            g_free(config);
            g_free(spkr_map);
            return;
        }
        if (key.compare("surr_spk_left") == 0) {
            char *value = static_cast<char *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %s \n", value);
            ADK_LOG_INFO(LOGTAG " value %s ", value);
            for (int i = 0; (i < config->channel_count) && (i < channel_position_.size()); i++) {
                if (channel_position_[i] == BMGT_CHID_LEFT_BACK) {
                    if (strcmp(value, "large") == 0) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_LEFT_BACK;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_LARGE;
                    } else if (strcmp(value, "small") == 0) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_LEFT_BACK;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_SMALL;
                    } else if (strcmp(value, "no") == 0) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_NONE;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_DEFAULT;
                    } else {
                        ADK_LOG_ERROR(LOGTAG " wrong input");
                        break;
                    }
                    g_object_set(G_OBJECT(melod_bassmanagement_), "ch-spkr-map", spkr_map, NULL);
                }
            }
            if (update_from_audio_manager) {
                am_melod_props_.bass_management.surround_speaker_left =
                    std::string(static_cast<char *>(value_p));
                ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.surround_speaker_left"
                    " updated to %s", __func__,
                    am_melod_props_.bass_management.surround_speaker_left.c_str());
            }
        } else if (key.compare("surr_spk_right") == 0) {
            char *value = static_cast<char *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %s ", value);
            ADK_LOG_INFO(LOGTAG  " value %s ", value);
            for (int i = 0; (i < config->channel_count) && (i < channel_position_.size()); i++) {
                if (channel_position_[i] == BMGT_CHID_RIGHT_BACK) {
                    if (strcmp(value, "large") == 0) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_RIGHT_BACK;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_LARGE;
                    } else if (strcmp(value, "small") == 0) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_RIGHT_BACK;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_SMALL;
                    } else if (strcmp(value, "no") == 0) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_NONE;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_DEFAULT;
                    } else {
                        ADK_LOG_ERROR(LOGTAG " wrong input");
                        break;
                    }
                    g_object_set(G_OBJECT(melod_bassmanagement_), "ch-spkr-map", spkr_map, NULL);
                }
            }
            if (update_from_audio_manager) {
                am_melod_props_.bass_management.surround_speaker_right =
                    std::string(static_cast<char *>(value_p));
                ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.surround_speaker_right"
                    " updated to %s", __func__,
                    am_melod_props_.bass_management.surround_speaker_right.c_str());
            }
        } else if (key.compare("surr_h_left") == 0) {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", *static_cast<bool *>(value_p));
            ADK_LOG_INFO(LOGTAG  " value %d \n", *static_cast<bool *>(value_p));
            for (int i = 0; (i < config->channel_count) && (i < channel_position_.size()); i++) {
                if (channel_position_[i] == BMGT_CHID_LEFT_BACK_HEIGHT) {
                    if (*(bool *)value_p) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_LEFT_BACK_HEIGHT;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_LARGE;
                    } else {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_NONE;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_DEFAULT;
                    }
                    g_object_set(G_OBJECT(melod_bassmanagement_), "ch-spkr-map", spkr_map, NULL);
                }
            }
            if (update_from_audio_manager) {
                am_melod_props_.bass_management.spk_surr_height_left =
                    *static_cast<bool *>(value_p);
                ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.spk_surr_height_left "
                    "updated to %d", __func__,
                    am_melod_props_.bass_management.spk_surr_height_left);
            }
        } else if (key.compare("surr_h_right") == 0) {
            bool value = *static_cast<bool *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", value);
            ADK_LOG_INFO(LOGTAG " value %d \n", value);
            for (int i = 0; (i < config->channel_count) && (i < channel_position_.size()); i++) {
                if (channel_position_[i] == BMGT_CHID_RIGHT_BACK_HEIGHT) {
                    if (value) {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_RIGHT_BACK_HEIGHT;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_LARGE;
                    } else {
                        spkr_map->ch_spkr[i].id = BMGT_CHID_NONE;
                        spkr_map->ch_spkr[i].size = BMGT_SIZE_DEFAULT;
                    }
                    g_object_set(G_OBJECT(melod_bassmanagement_), "ch-spkr-map", spkr_map, NULL);
                }
            }
            if (update_from_audio_manager) {
                am_melod_props_.bass_management.spk_surr_height_right =
                    *static_cast<bool *>(value_p);
                ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.spk_surr_height_right "
                    "updated to %d", __func__,
                    am_melod_props_.bass_management.spk_surr_height_right);
            }
        }
        g_free(spkr_map);
        g_free(config);
    } else if (key.compare("freq_stage1") == 0) {
        bmgt_par_auto_setup_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "auto-setup", &payload_ptr, NULL);
        if (payload_ptr) {
            payload_ptr->stage1_freq = *static_cast<uint16_t *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->stage1_freq);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->stage1_freq);
            g_object_set(
                G_OBJECT(melod_bassmanagement_), "auto-setup", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.corner_freq_bass_stage1 =
                *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.corner_freq_bass_stage1 "
                "updated to %d",__func__, am_melod_props_.bass_management.corner_freq_bass_stage1);
        }
    } else if (key.compare("freq_stage2") == 0) {
        bmgt_par_auto_setup_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "auto-setup", &payload_ptr, NULL);
        if (payload_ptr) {
            payload_ptr->stage2_freq = *static_cast<uint16_t *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->stage2_freq);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->stage2_freq);
            g_object_set(
                G_OBJECT(melod_bassmanagement_), "auto-setup", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.corner_freq_bass_stage2 =
                *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.corner_freq_bass_stage2 "
                "updated to %d",__func__, am_melod_props_.bass_management.corner_freq_bass_stage2);
        }
    } else if (key.compare("lfe_gain") == 0) {
        bmgt_par_lfe_sub_gain_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "lfe-sub-gain", &payload_ptr, NULL);
        if (payload_ptr) {
            payload_ptr->lfe_gain = *static_cast<int32_t *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->lfe_gain);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->lfe_gain);
            g_object_set(
                G_OBJECT(melod_bassmanagement_), "lfe-sub-gain", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.lfe_gain =
                *static_cast<int32_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.lfe_gain "
                "updated to %d",__func__, am_melod_props_.bass_management.lfe_gain);
        }
    } else if (key.compare("sub_gain") == 0) {
        bmgt_par_lfe_sub_gain_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "lfe-sub-gain", &payload_ptr, NULL);
        if (payload_ptr) {
            payload_ptr->sub_gain = *static_cast<int32_t *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->sub_gain);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->sub_gain);
            g_object_set(
                G_OBJECT(melod_bassmanagement_), "lfe-sub-gain", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.sub_gain =
                *static_cast<int32_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.sub_gain "
                "updated to %d",__func__, am_melod_props_.bass_management.sub_gain);
        }
    } else if (key.compare("input_gain") == 0) {
        bmgt_par_io_gain_param_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "io-gain", &payload_ptr, NULL);
        if (payload_ptr) {
            payload_ptr->input_gain = *static_cast<int32_t *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->input_gain);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->input_gain);
            g_object_set(
                G_OBJECT(melod_bassmanagement_), "io-gain", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.input_gain =
                *static_cast<int32_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.input_gain "
                "updated to %d",__func__, am_melod_props_.bass_management.input_gain);
        }
    } else if (key.compare("output_gain") == 0) {
        bmgt_par_io_gain_param_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_bassmanagement_), "io-gain", &payload_ptr, NULL);
        if (payload_ptr) {
            payload_ptr->output_gain = *static_cast<int32_t *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->output_gain);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->output_gain);
            g_object_set(
                G_OBJECT(melod_bassmanagement_), "io-gain", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.bass_management.output_gain =
                *static_cast<int32_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.output_gain "
                "updated to %d",__func__, am_melod_props_.bass_management.output_gain);
        }
    } else {
        ADK_LOG_ERROR(LOGTAG " key %s not supported", key);
    }
}

void MediaPlayerPrivate::DRCHelper(std::string key, void *value_p, bool update_from_audio_manager) {
    ADK_LOG_INFO(LOGTAG " In %s function", __func__);
    const gchar *name;
    std::unique_ptr<const gchar, gcharFree> name_ptr;

    if (!melod_drc_ || key.empty() || !value_p) {
        ADK_LOG_ERROR(LOGTAG
            " %s :: Line %d, melod_drc is null \n"
            "or key is null \n or value is null",
            __func__, __LINE__);
        return;
    }
    ADK_LOG_INFO(LOGTAG " %s :: Line %d, started function\n key: %s \n", __func__, __LINE__, key.c_str());

    if (key.compare("enable") == 0) {
        ADK_LOG_INFO(LOGTAG " Enabling DRC");
        mbdrc_par_drc_state_t payload;
        payload.enable = *static_cast<uint16_t *>(value_p);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d ", payload.enable);
        ADK_LOG_INFO(LOGTAG " value %d ", payload.enable);
        g_object_set(
            G_OBJECT(melod_drc_), "enable", &payload, NULL);
        if (update_from_audio_manager) {
            am_melod_props_.drc.enable = *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.drc.enable updated to %d", __func__,
                am_melod_props_.drc.enable);
        }
    } else if (key.compare("mode") == 0) {
        ADK_LOG_INFO(LOGTAG " Setting DRC mode");
        mbdrc_par_mode_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_drc_), "mode", &payload_ptr, NULL);
        g_object_get(G_OBJECT(melod_drc_), "name", &name, NULL);
        name_ptr.reset(name);
        ADK_LOG_INFO(LOGTAG " The element is %s", name);
        if (payload_ptr != NULL) {
            char *value = static_cast<char *>(value_p);
            if (strcmp(value, "off") == 0) {
                payload_ptr->drc_mode = MBDRC_MODE_OFF;
            } else if (strcmp(value, "night_plus") == 0) {
                payload_ptr->drc_mode = MBDRC_MODE_NIGHT;
            } else if (strcmp(value, "volume_plus") == 0) {
                payload_ptr->drc_mode = MBDRC_MODE_VOLUME;
            } else {
                ADK_LOG_ERROR(LOGTAG " wrong input %s", value);
                g_free(payload_ptr);
                return;
            }

            GST_CAT_DEBUG(GST_CAT_DEFAULT, " value_str %s value %d \n", value, payload_ptr->drc_mode);
            ADK_LOG_INFO(LOGTAG " value_str %s value %d", value, payload_ptr->drc_mode);
            g_object_set(G_OBJECT(melod_drc_), "mode", payload_ptr, NULL);
            g_free(payload_ptr);
        } else {
            ADK_LOG_ERROR(LOGTAG "Payload_ptr is null");
        }
        if (update_from_audio_manager) {
            am_melod_props_.drc.mode = std::string(static_cast<char *>(value_p));
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.drc.mode updated to %s", __func__,
                am_melod_props_.drc.mode.c_str());
        }
    } else if (key.compare("ref_level") == 0) {
        mbdrc_par_mode_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_drc_), "mode", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            payload_ptr->refLevel = *static_cast<int16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "DRC reference level value being set is %d \n", payload_ptr->refLevel);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->refLevel);
            g_object_set(G_OBJECT(melod_drc_), "mode", payload_ptr, NULL);
            g_object_get(G_OBJECT(melod_drc_), "name", &name, NULL);
            name_ptr.reset(name);
            g_free(payload_ptr);
        } else {
            ADK_LOG_ERROR(LOGTAG " Payload_ptr is null");
        }
        if (update_from_audio_manager) {
            am_melod_props_.drc.ref_level = *static_cast<int16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.drc.ref_level updated to %d", __func__,
                am_melod_props_.drc.ref_level);
        }
    } else {
        ADK_LOG_ERROR(LOGTAG " key %s not supported", key.c_str());
    }
}

void MediaPlayerPrivate::MatrixHelper(std::string key, void *value_p, bool update_from_audio_manager)
{
    if (!melod_matrix_ || key.empty() || !value_p) {
        ADK_LOG_ERROR(LOGTAG
            " %s :: Line %d, melod_matrix is null \n"
            "or key is null \n or value is null",
            __func__, __LINE__);
        return;
    }
    ADK_LOG_INFO(LOGTAG " In %s key %s ", __func__, key.c_str());
    if (key.compare("enable") == 0) {
        matrix_par_state_t payload;
        payload.enable = *static_cast<uint16_t *>(value_p);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "enable: value %d \n", payload.enable);
        ADK_LOG_INFO(LOGTAG " enable: value %d \n", payload.enable);
        g_print("enable: value %d \n", payload.enable);
        g_object_set(
            G_OBJECT(melod_matrix_), "enable", &payload, NULL);
        if (update_from_audio_manager) {
            am_melod_props_.matrix.enable = *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.matrix.enable updated to %d", __func__,
                am_melod_props_.matrix.enable);
        }
    } else if (key.compare("mode") == 0) {
        matrix_par_ctrl_config_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_matrix_), "ctrl-config", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            char *value = static_cast<char *>(value_p);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "mode: value = %s\n", value);
            ADK_LOG_INFO(LOGTAG " mode: value = %s\n", value);
            if (strcmp(value, "movie") == 0) {
                payload_ptr->decoder_mode = MATRIX_PAR_CTRL_CONFIG_DECODER_MOVIE;
            } else if (strcmp(value, "music") == 0) {
                payload_ptr->decoder_mode = MATRIX_PAR_CTRL_CONFIG_DECODER_MUSIC;
            } else {
                ADK_LOG_ERROR(LOGTAG " wrong input, value = %s", value);
                g_free(payload_ptr);
                return;
            }
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d", payload_ptr->decoder_mode);
            ADK_LOG_INFO(LOGTAG  "value %d \n", payload_ptr->decoder_mode);
            g_object_set(G_OBJECT(melod_matrix_), "ctrl-config", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.matrix.mode = std::string(static_cast<char *>(value_p));
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.matrix.mode updated to %s", __func__,
                am_melod_props_.matrix.mode.c_str());
        }
    } else {
        ADK_LOG_ERROR(LOGTAG " key %s not supported", key.c_str());
    }
}

void MediaPlayerPrivate::AroundHelper(std::string key, void *value_p, bool update_from_audio_manager)
{
    if (!melod_around_ || key.empty() || !value_p) {
        ADK_LOG_ERROR(LOGTAG
            " %s :: Line %d, melod_around is null \n"
            "or key is null \n or value is null",
            __func__, __LINE__);
        return;
    }
    ADK_LOG_INFO(LOGTAG " In %s  key %s", __func__, key.c_str());
    if (key.compare("enable") == 0) {
        around_par_state_t payload;
        payload.enable = *static_cast<uint16_t *>(value_p);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload.enable);
        ADK_LOG_INFO(LOGTAG " value %d \n", payload.enable);
        g_object_set(G_OBJECT(melod_around_), "enable", &payload, NULL);
        if (update_from_audio_manager) {
            am_melod_props_.around_pro.enable = *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.around_pro.enable updated to %d", __func__,
                am_melod_props_.around_pro.enable);
        }
    } else if (key.compare("effect") == 0) {
        around_par_effect_t *payload_ptr = NULL;
        g_object_get(
            G_OBJECT(melod_around_), "effect-strength", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            uint16_t *value = static_cast<uint16_t *>(value_p);
            payload_ptr->strength_surround = *value;
            payload_ptr->strength_spatial = AROUND_PAR_EFFECT_STRENGTH_SPATIAL_RECOMMENDED;
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->strength_surround);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->strength_surround);
            g_object_set(G_OBJECT(melod_around_), "effect-strength", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.around_pro.effect = *static_cast<uint16_t *>(value_p);
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.around_pro.effect updated to %d", __func__,
                am_melod_props_.around_pro.effect);
        }
    } else if (key.compare("mode") == 0) {
        around_par_ctrl_config_t *payload_ptr = NULL;
        g_object_get(G_OBJECT(melod_around_), "ctrl-config", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            char *value = static_cast<char *>(value_p);
            if (strcmp(value, "movie") == 0) {
                payload_ptr->mode_center = AROUND_PAR_CTRL_CONFIG_CENTER_MODE_MOVIE;
            } else if (strcmp(value, "music") == 0) {
                payload_ptr->mode_center = AROUND_PAR_CTRL_CONFIG_CENTER_MODE_MUSIC;
            } else {
                ADK_LOG_ERROR(LOGTAG "wrong input, value = %s\n", value);
                g_free(payload_ptr);
                return;
            }
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "value %d \n", payload_ptr->mode_center);
            ADK_LOG_INFO(LOGTAG " value %d \n", payload_ptr->mode_center);
            g_object_set(G_OBJECT(melod_around_), "ctrl-config", payload_ptr, NULL);
            g_free(payload_ptr);
        }
        if (update_from_audio_manager) {
            am_melod_props_.around_pro.mode = std::string(static_cast<char *>(value_p));
            ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.around_pro.mode updated to %s", __func__,
                am_melod_props_.around_pro.mode.c_str());
        }
    } else {
        ADK_LOG_ERROR(LOGTAG " key %s not supported", key.c_str());
    }
}

int MediaPlayerPrivate::MelodGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    g_print("%s :: Line %d, started function\n", __func__, __LINE__);
    ADK_LOG_INFO(LOGTAG  "%s :: Line %d, started function", __func__, __LINE__);
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        ADK_LOG_ERROR(LOGTAG " error code r = %d %s", r, err->message);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kMelodBin, m);
}

uint16_t MediaPlayerPrivate::StrToCHID(std::string channel_str) {
    uint16_t chid;
    if (channel_str.compare("front-left") == 0) {
        chid = BMGT_CHID_LEFT_FRONT;
    } else if (channel_str.compare("front-right") == 0) {
        chid = BMGT_CHID_RIGHT_FRONT;
    } else if (channel_str.compare("front-center") == 0) {
        chid = BMGT_CHID_CENTER_FRONT;
    } else if (channel_str.compare("lfe") == 0) {
        chid = BMGT_CHID_LFE;
    } else if (channel_str.compare("rear-left") == 0) {
        chid = BMGT_CHID_LEFT_BACK;
    } else if (channel_str.compare("rear-right") == 0) {
        chid = BMGT_CHID_RIGHT_BACK;
    } else if (channel_str.compare("side-left") == 0) {
        chid = BMGT_CHID_LEFT_SURROUND;
    } else if (channel_str.compare("side-right") == 0) {
        chid = BMGT_CHID_RIGHT_SURROUND;
    } else if (channel_str.compare("top-front-left") == 0) {
        chid = BMGT_CHID_LEFT_FRONT_HEIGHT;
    } else if (channel_str.compare("top-front-right") == 0) {
        chid = BMGT_CHID_RIGHT_FRONT_HEIGHT;
    } else if (channel_str.compare("top-rear-left") == 0) {
        chid = BMGT_CHID_LEFT_BACK_HEIGHT;
    } else if (channel_str.compare("top-rear-right") == 0) {
        chid = BMGT_CHID_RIGHT_BACK_HEIGHT;
    } else {
        chid = BMGT_CHID_NONE;
    }
    return chid;
}

uint16_t MediaPlayerPrivate::StrToCHIDAround(std::string channel_str) {
    uint16_t chid = AROUND_PAR_CHMAP_ID_NONE;
    if (channel_str == "front-left") {
        chid = AROUND_PAR_CHMAP_ID_LEFT_FRONT;
    } else if (channel_str == "front-right") {
        chid = AROUND_PAR_CHMAP_ID_RIGHT_FRONT;
    } else if (channel_str == "front-center") {
        chid = AROUND_PAR_CHMAP_ID_CENTER_FRONT;
    } else if (channel_str == "lfe") {
        chid = AROUND_PAR_CHMAP_ID_LFE;
    } else if (channel_str == "rear-left") {
        chid = AROUND_PAR_CHMAP_ID_LEFT_BACK;
    } else if (channel_str == "rear-right") {
        chid = AROUND_PAR_CHMAP_ID_RIGHT_BACK;
    } else if (channel_str == "side-left") {
        chid = AROUND_PAR_CHMAP_ID_LEFT_SURROUND;
    } else if (channel_str == "side-right") {
        chid = AROUND_PAR_CHMAP_ID_RIGHT_SURROUND;
    }
    return chid;
}

uint16_t MediaPlayerPrivate::StrToCHIDMatrix(std::string channel_str) {
    uint16_t chid = MATRIX_PAR_CHMAP_ID_NONE;
    if (channel_str == "front-left") {
        chid = MATRIX_PAR_CHMAP_ID_LEFT_FRONT;
    } else if (channel_str == "front-right") {
        chid = MATRIX_PAR_CHMAP_ID_RIGHT_FRONT;
    } else if (channel_str == "front-center") {
        chid = MATRIX_PAR_CHMAP_ID_CENTER_FRONT;
    } else if (channel_str == "lfe") {
        chid = MATRIX_PAR_CHMAP_ID_LFE;
    } else if (channel_str == "rear-left") {
        chid = MATRIX_PAR_CHMAP_ID_LEFT_BACK;
    } else if (channel_str == "rear-right") {
        chid = MATRIX_PAR_CHMAP_ID_RIGHT_BACK;
    } else if (channel_str == "side-left") {
        chid = MATRIX_PAR_CHMAP_ID_LEFT_SURROUND;
    } else if (channel_str == "side-right") {
        chid = MATRIX_PAR_CHMAP_ID_RIGHT_SURROUND;
    }
    return chid;
}

uint16_t MediaPlayerPrivate::PositionToCHIDMatrix(GstAudioChannelPosition position) {
    uint16_t chid;
    switch (position) {
        case GST_AUDIO_CHANNEL_POSITION_MONO:
        case GST_AUDIO_CHANNEL_POSITION_FRONT_LEFT:
            chid = MATRIX_PAR_CHMAP_ID_LEFT_FRONT;
            break;
        case GST_AUDIO_CHANNEL_POSITION_FRONT_RIGHT:
            chid = MATRIX_PAR_CHMAP_ID_RIGHT_FRONT;
            break;
        case GST_AUDIO_CHANNEL_POSITION_FRONT_CENTER:
            chid = MATRIX_PAR_CHMAP_ID_CENTER_FRONT;
            break;
        case GST_AUDIO_CHANNEL_POSITION_LFE1:
            chid = MATRIX_PAR_CHMAP_ID_LFE;
            break;
        case GST_AUDIO_CHANNEL_POSITION_REAR_LEFT:
            chid = MATRIX_PAR_CHMAP_ID_LEFT_BACK;
            break;
        case GST_AUDIO_CHANNEL_POSITION_REAR_RIGHT:
            chid = MATRIX_PAR_CHMAP_ID_RIGHT_BACK;
            break;
        case GST_AUDIO_CHANNEL_POSITION_SURROUND_LEFT:
        case GST_AUDIO_CHANNEL_POSITION_SIDE_LEFT:
            chid = MATRIX_PAR_CHMAP_ID_LEFT_SURROUND;
            break;
        case GST_AUDIO_CHANNEL_POSITION_SURROUND_RIGHT:
        case GST_AUDIO_CHANNEL_POSITION_SIDE_RIGHT:
            chid = MATRIX_PAR_CHMAP_ID_RIGHT_SURROUND;
            break;
        case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_LEFT:
        case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_RIGHT:
        case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_LEFT:
        case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_RIGHT:
        default:
            chid = MATRIX_PAR_CHMAP_ID_NONE;
            break;
    }
    return chid;
}

uint16_t MediaPlayerPrivate::PositionToCHIDAround(GstAudioChannelPosition position) {
    uint16_t chid;
    switch (position) {
        case GST_AUDIO_CHANNEL_POSITION_MONO:
        case GST_AUDIO_CHANNEL_POSITION_FRONT_LEFT:
            chid = AROUND_PAR_CHMAP_ID_LEFT_FRONT;
            break;
        case GST_AUDIO_CHANNEL_POSITION_FRONT_RIGHT:
            chid = AROUND_PAR_CHMAP_ID_RIGHT_FRONT;
            break;
        case GST_AUDIO_CHANNEL_POSITION_FRONT_CENTER:
            chid = AROUND_PAR_CHMAP_ID_CENTER_FRONT;
            break;
        case GST_AUDIO_CHANNEL_POSITION_LFE1:
            chid = AROUND_PAR_CHMAP_ID_LFE;
            break;
        case GST_AUDIO_CHANNEL_POSITION_REAR_LEFT:
            chid = AROUND_PAR_CHMAP_ID_LEFT_BACK;
            break;
        case GST_AUDIO_CHANNEL_POSITION_REAR_RIGHT:
            chid = AROUND_PAR_CHMAP_ID_RIGHT_BACK;
            break;
        case GST_AUDIO_CHANNEL_POSITION_SURROUND_LEFT:
        case GST_AUDIO_CHANNEL_POSITION_SIDE_LEFT:
            chid = AROUND_PAR_CHMAP_ID_LEFT_SURROUND;
            break;
        case GST_AUDIO_CHANNEL_POSITION_SURROUND_RIGHT:
        case GST_AUDIO_CHANNEL_POSITION_SIDE_RIGHT:
            chid = AROUND_PAR_CHMAP_ID_RIGHT_SURROUND;
            break;
        case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_LEFT:
        case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_RIGHT:
        case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_LEFT:
        case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_RIGHT:
        default:
            chid = AROUND_PAR_CHMAP_ID_NONE;
            break;
    }
    return chid;
}

void MediaPlayerPrivate::MelodBMInit(){
    ADK_LOG_INFO(LOGTAG "initializing melod_bassmanagement");

    int max_channel = hw_channel_count_;
    // BassManagement supports max channel configuration 7.1.4,
    // so max number of hw_channel_count_ supported is 12
    if (max_channel > 12) {
        max_channel = 12;
    }
    bmgt_par_ch_spkr_map_t *spkr_map = (bmgt_par_ch_spkr_map_t *)malloc((sizeof(bmgt_par_ch_spkr_t) * (max_channel)));
    g_assert(spkr_map);
    channel_position_.resize(max_channel);
    int i = 0;
    for (auto it = channel_string_.begin(); it != channel_string_.end(); ++it) {
        int index = std::distance(channel_string_.begin(), it);
        if((index+1) > max_channel)
            break;
        g_print("STRING from db is %s\n", it->c_str());
        spkr_map->ch_spkr[i].id = StrToCHID(it->c_str());
        channel_position_[i] = spkr_map->ch_spkr[i].id;
        if (spkr_map->ch_spkr[i].id != BMGT_CHID_LFE)
            spkr_map->ch_spkr[i].size = BMGT_SIZE_SMALL;
        else
            spkr_map->ch_spkr[i].size = BMGT_SIZE_LARGE;
        i++;
    }

    // Setting BMGT CONFIG
    // Get default values of BMGT CONFIG from plugin
    bmgt_config_t *config = NULL;
    g_object_get(G_OBJECT(melod_bassmanagement_), "bmgt-config", &config, NULL);
    if (config) {
        // modify properties
        config->channel_count = hw_channel_count_;           // total hw_channel_count_ containing height
        config->height_channel_count = hw_height_channels_;  // get from channel map
        config->sample_rate = sample_rate_;                  // sample rate of the input stream

        // set bmgt config
        g_object_set(G_OBJECT(melod_bassmanagement_), "bmgt-config", config, NULL);

        // set speaker channel map
        g_object_set(G_OBJECT(melod_bassmanagement_), "ch-spkr-map", spkr_map, NULL);
    } else {
        g_printerr("bmgt-config failed to update, melod_bassmanagement is faild to initialize \n");
        ADK_LOG_INFO(LOGTAG "bmgt-config failed to update, melod_bassmanagement is faild to initialize");

    }
    g_free(config);
    g_free(spkr_map);

    char *value_char;
    std::string value_str;
    ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.enable value : %d", __func__,
        am_melod_props_.bass_management.enable);
    BMHelper("enable", &am_melod_props_.bass_management.enable);

    ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.sub_woofer_out value : %d",
        __func__, am_melod_props_.bass_management.sub_woofer_out);
    BMHelper("sub_woofer_out", &am_melod_props_.bass_management.sub_woofer_out);

    ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.surround_speaker_left value : %s",
        __func__, am_melod_props_.bass_management.surround_speaker_left.c_str());
    value_str = am_melod_props_.bass_management.surround_speaker_left;
    value_char = const_cast<char *>(value_str.c_str());
    BMHelper("surr_spk_left", value_char);

    ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.surround_speaker_right value : %s",
        __func__, am_melod_props_.bass_management.surround_speaker_right.c_str());
    value_str = am_melod_props_.bass_management.surround_speaker_right;
    value_char = const_cast<char *>(value_str.c_str());
    BMHelper("surr_spk_right", value_char);

    ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.spk_surr_height_left value : %d",
        __func__, am_melod_props_.bass_management.spk_surr_height_left);
    BMHelper("surr_h_left", &am_melod_props_.bass_management.spk_surr_height_left);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.spk_surr_height_right"
        " value : %d", __func__, am_melod_props_.bass_management.spk_surr_height_right);
    BMHelper("surr_h_right", &am_melod_props_.bass_management.spk_surr_height_right);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.corner_freq_bass_stage1 value : %d",
        __func__, am_melod_props_.bass_management.corner_freq_bass_stage1);
    BMHelper("freq_stage1", &am_melod_props_.bass_management.corner_freq_bass_stage1);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.corner_freq_bass_stage2 value : %d",
        __func__, am_melod_props_.bass_management.corner_freq_bass_stage2);
    BMHelper("freq_stage2", &am_melod_props_.bass_management.corner_freq_bass_stage2);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.lfe_gain value : %d",
        __func__, am_melod_props_.bass_management.lfe_gain);
    BMHelper("lfe_gain", &am_melod_props_.bass_management.lfe_gain);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.sub_gain value : %d",
        __func__, am_melod_props_.bass_management.sub_gain);
    BMHelper("sub_gain", &am_melod_props_.bass_management.sub_gain);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.input_gain value : %d",
        __func__, am_melod_props_.bass_management.input_gain);
    BMHelper("input_gain", &am_melod_props_.bass_management.input_gain);

    ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.output_gain value : %d",
        __func__, am_melod_props_.bass_management.output_gain);
    BMHelper("output_gain", &am_melod_props_.bass_management.output_gain);
}


void MediaPlayerPrivate::MelodInit() {
    ADK_LOG_INFO(LOGTAG "%s started function", __func__);

    std::vector<GstAudioChannelPosition> position;
    position.resize(channel_count_);
    if (gst_audio_channel_positions_from_mask(channel_count_, channel_mask_, position.data()) < 0) {
        ADK_LOG_ERROR(LOGTAG "%s , failed to get position from channel mask", __func__);
        GST_CAT_ERROR(GST_CAT_DEFAULT, "%s , failed to get position from channel mask", __func__);
    }

    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodmultibanddrc")) {
        ADK_LOG_INFO(LOGTAG "initializing melod_drc");

        mbdrc_config_t *payload_ptr = NULL;
        g_object_get(G_OBJECT(melod_drc_), "mbdrc-config", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            payload_ptr->channel_count = (uint16_t)channel_count_;
            g_object_set(G_OBJECT(melod_drc_), "mbdrc-config", payload_ptr, NULL);
        }
        g_free(payload_ptr);

        std::string value_str;
        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.drc.enable value : %d", __func__,
            am_melod_props_.drc.enable);
        DRCHelper("enable", &am_melod_props_.drc.enable);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.drc.mode value : %s", __func__,
            am_melod_props_.drc.mode.c_str());
        value_str = am_melod_props_.drc.mode;
        char *value_char = const_cast<char *>(value_str.c_str());
        DRCHelper("mode", value_char);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.drc.ref_level value : %d", __func__,
            am_melod_props_.drc.ref_level);
        DRCHelper("ref_level", &am_melod_props_.drc.ref_level);
    }

    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodmatrix")) {
        ADK_LOG_INFO(LOGTAG "Initializing melod_matrix");

        // disable melod_matrix if input channel is more then 8
        // 8 is max channel matrix upmix to.
        // set input channel_count
        matrix_config_t *payload_ptr = NULL;
        g_object_get(G_OBJECT(melod_matrix_), "matrix-config", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            if (!gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaround"))
                payload_ptr->channel_count = (hw_channel_count_ - hw_height_channels_);
            else
                payload_ptr->channel_count = 6;
            g_object_set(G_OBJECT(melod_matrix_), "matrix-config", payload_ptr, NULL);
        }
        // set input channel map
        matrix_par_chmap_in_t *chmap_in = NULL;
        g_object_get(G_OBJECT(melod_matrix_), "chmap-in", &chmap_in, NULL);
        for (int i = 0; i < std::min(channel_count_, 8) ; i++) {
            chmap_in->chmap_in_ch[i].ch_id = PositionToCHIDMatrix(position[i]);
        }
        g_object_set(G_OBJECT(melod_matrix_), "chmap-in", chmap_in, NULL);
        // set output channel map
        matrix_par_chmap_out_t *chmap_out = NULL;
        g_object_get(G_OBJECT(melod_matrix_), "chmap-out", &chmap_out, NULL);
        int i = 0;
        int out_channel_cnt = payload_ptr->channel_count;
        for (auto it = channel_string_.begin(); it != channel_string_.end(); ++it) {
            int index = std::distance(channel_string_.begin(), it);
            if((index+1) > std::min(out_channel_cnt, 8))
                break;
            g_print("MATRIX: STRING from db is %s\n", it->c_str());
            chmap_out->chmap_out_ch[i].ch_id = StrToCHIDMatrix(it->c_str());
            i++;
            chmap_out->chmap_out_ch[i].ch_id = StrToCHIDMatrix(it->c_str());
        }
        g_object_set(G_OBJECT(melod_matrix_), "chmap-out", chmap_out, NULL);
        g_free(chmap_in);
        g_free(chmap_out);
        g_free(payload_ptr);

        std::string value_str;
        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.matrix.enable value : %d", __func__,
            am_melod_props_.matrix.enable);
        MatrixHelper("enable", &am_melod_props_.matrix.enable);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.matrix.mode value : %s", __func__,
            am_melod_props_.matrix.mode.c_str());
        value_str = am_melod_props_.matrix.mode;
        char *value_char = const_cast<char *>(value_str.c_str());
        MatrixHelper("mode", value_char);
    }

    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaround")) {
        ADK_LOG_INFO(LOGTAG "initializing melod_around");

        // disable melod_matrix if input channel is more then 8
        // 8 is max channel matrix upmix to.
        // set input channel_count
        around_config_t *payload_ptr = NULL;
        g_object_get(G_OBJECT(melod_around_), "around-config", &payload_ptr, NULL);
        if (payload_ptr != NULL) {
            if (!gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodmatrix"))
                payload_ptr->channel_count = channel_count_;
            else
                payload_ptr->channel_count = 6;
            g_object_set(G_OBJECT(melod_around_), "around-config", payload_ptr, NULL);
        }

        // set input channel map
        around_par_chmap_in_t *chmap_in = NULL;
        int in_channel_cnt = payload_ptr->channel_count;
        g_object_get(G_OBJECT(melod_around_), "chmap-in", &chmap_in, NULL);
        for (int i = 0; i < std::min(in_channel_cnt, 8); i++) {
            chmap_in->chmap_in_ch[i].ch_id = PositionToCHIDAround(position[i]);
        }

        g_object_set(G_OBJECT(melod_around_), "chmap-in", chmap_in, NULL);
        g_free(chmap_in);

        around_par_chmap_out_t *chmap_out = NULL;
        int i = 0;
        g_object_get(G_OBJECT(melod_around_), "chmap-out", &chmap_out, NULL);
        for (auto it = channel_string_.begin(); it != channel_string_.end(); ++it) {
            int index = std::distance(channel_string_.begin(), it);
            if((index+1) > std::min((hw_channel_count_ - hw_height_channels_), 8))
                break;
            g_print("AROUND: STRING from db is %s\n", it->c_str());
            chmap_out->chmap_out_ch[i].ch_id = StrToCHIDAround(it->c_str());
            i++;
        }
        g_object_set(G_OBJECT(melod_around_), "chmap-out", chmap_out, NULL);
        g_free(chmap_out);
        g_free(payload_ptr);

        char *value_char;
        std::string value_str;
        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.around_pro.enable value : %d", __func__,
            am_melod_props_.around_pro.enable);
        AroundHelper("enable", &am_melod_props_.around_pro.enable);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.around_pro.mode value : %s", __func__,
            am_melod_props_.around_pro.mode.c_str());
        value_str = am_melod_props_.around_pro.mode;
        value_char = const_cast<char *>(value_str.c_str());
        AroundHelper("mode", value_char);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.around_pro.effect value : %d", __func__,
            am_melod_props_.around_pro.effect);
        AroundHelper("effect", &am_melod_props_.around_pro.effect);
    }

    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodbassmanagement")) {
        ADK_LOG_INFO(LOGTAG "initializing melod_bassmanagement");

        int max_channel = hw_channel_count_;
        // BassManagement supports max channel configuration 7.1.4,
        // so max number of hw_channel_count_ supported is 12
        if (max_channel > 12) {
            max_channel = 12;
        }
        bmgt_par_ch_spkr_map_t *spkr_map = (bmgt_par_ch_spkr_map_t *)malloc((sizeof(bmgt_par_ch_spkr_t) * (max_channel)));
        g_assert(spkr_map);
        channel_position_.resize(max_channel);
        int i = 0;
        g_print("BM init: %d\n", max_channel);
        for (auto it = channel_string_.begin(); it != channel_string_.end(); ++it) {
            int index = std::distance(channel_string_.begin(), it);
            if((index+1) > max_channel)
                break;
            g_print("STRING from db is %s\n", it->c_str());
            spkr_map->ch_spkr[i].id = StrToCHID(it->c_str());
            channel_position_[i] = spkr_map->ch_spkr[i].id;
            if (spkr_map->ch_spkr[i].id != BMGT_CHID_LFE)
                spkr_map->ch_spkr[i].size = BMGT_SIZE_SMALL;
            else
                spkr_map->ch_spkr[i].size = BMGT_SIZE_LARGE;
            i++;
        }

        // Setting BMGT CONFIG
        // Get default values of BMGT CONFIG from plugin
        bmgt_config_t *config = NULL;
        g_object_get(G_OBJECT(melod_bassmanagement_), "bmgt-config", &config, NULL);
        if (config) {
            // modify properties
            config->channel_count = hw_channel_count_;           // total hw_channel_count_ containing height
            config->height_channel_count = hw_height_channels_;  // get from channel map
            config->sample_rate = sample_rate_;                  // sample rate of the input stream

            // set bmgt config
            g_object_set(G_OBJECT(melod_bassmanagement_), "bmgt-config", config, NULL);

            // set speaker channel map
            g_object_set(G_OBJECT(melod_bassmanagement_), "ch-spkr-map", spkr_map, NULL);
        } else {
            g_printerr("bmgt-config failed to update, melod_bassmanagement is faild to initialize \n");
            ADK_LOG_INFO(LOGTAG "bmgt-config failed to update, melod_bassmanagement is faild to initialize");

        }
        g_free(config);
        g_free(spkr_map);

        char *value_char;
        std::string value_str;
        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.enable value : %d", __func__,
            am_melod_props_.bass_management.enable);
        BMHelper("enable", &am_melod_props_.bass_management.enable);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.sub_woofer_out value : %d",
            __func__, am_melod_props_.bass_management.sub_woofer_out);
        BMHelper("sub_woofer_out", &am_melod_props_.bass_management.sub_woofer_out);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.surround_speaker_left value : %s",
            __func__, am_melod_props_.bass_management.surround_speaker_left.c_str());
        value_str = am_melod_props_.bass_management.surround_speaker_left;
        value_char = const_cast<char *>(value_str.c_str());
        BMHelper("surr_spk_left", value_char);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.surround_speaker_right value : %s",
            __func__, am_melod_props_.bass_management.surround_speaker_right.c_str());
        value_str = am_melod_props_.bass_management.surround_speaker_right;
        value_char = const_cast<char *>(value_str.c_str());
        BMHelper("surr_spk_right", value_char);

        ADK_LOG_INFO(LOGTAG "%s, am_melod_props_.bass_management.spk_surr_height_left value : %d",
            __func__, am_melod_props_.bass_management.spk_surr_height_left);
        BMHelper("surr_h_left", &am_melod_props_.bass_management.spk_surr_height_left);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.spk_surr_height_right"
            " value : %d", __func__, am_melod_props_.bass_management.spk_surr_height_right);
        BMHelper("surr_h_right", &am_melod_props_.bass_management.spk_surr_height_right);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.corner_freq_bass_stage1 value : %d",
            __func__, am_melod_props_.bass_management.corner_freq_bass_stage1);
        BMHelper("freq_stage1", &am_melod_props_.bass_management.corner_freq_bass_stage1);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.corner_freq_bass_stage2 value : %d",
            __func__, am_melod_props_.bass_management.corner_freq_bass_stage2);
        BMHelper("freq_stage2", &am_melod_props_.bass_management.corner_freq_bass_stage2);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.lfe_gain value : %d",
            __func__, am_melod_props_.bass_management.lfe_gain);
        BMHelper("lfe_gain", &am_melod_props_.bass_management.lfe_gain);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.sub_gain value : %d",
            __func__, am_melod_props_.bass_management.sub_gain);
        BMHelper("sub_gain", &am_melod_props_.bass_management.sub_gain);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.input_gain value : %d",
            __func__, am_melod_props_.bass_management.input_gain);
        BMHelper("input_gain", &am_melod_props_.bass_management.input_gain);

        ADK_LOG_INFO(LOGTAG "%s am_melod_props_.bass_management.output_gain value : %d",
            __func__, am_melod_props_.bass_management.output_gain);
        BMHelper("output_gain", &am_melod_props_.bass_management.output_gain);
    }
}  // namespace adk
#endif  // MELOD_DOLBY_PP_PLUGINS

int MediaPlayerPrivate::HandleEffectsPropertyUpdate(sd_bus_message *m) {
    const char *contents = NULL;
    char type;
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
        } else if (std::string(key) == "GstVolume") {
            double gst_vol;
            r = sd_bus_message_peek_type(
                m, &type, &contents);
            if (r < 0) {
                ADK_LOG_ERROR(LOGTAG " Couldn't peek volume type\n");
                break;
            }
            r = sd_bus_message_enter_container(m, type, contents);
            if (r < 0) {
                ADK_LOG_ERROR(LOGTAG " Couldn't enter container\n");
                break;
            }
            r = sd_bus_message_read_basic(m, 'd', &gst_vol);
            if (r < 0) {
                ADK_LOG_ERROR(LOGTAG " Couldn't read volume\n");
                break;
            }

            double gst_vol1;
            g_object_get(G_OBJECT(playsink_), "volume", &gst_vol1, NULL);
            ADK_LOG_INFO(LOGTAG " The volume before is %f\n", gst_vol1);

            ADK_LOG_INFO(LOGTAG " The volume value coming from AM is %f\n", gst_vol);
            g_object_set(G_OBJECT(playsink_), "volume", gst_vol, NULL);

            double gst_vol2;
            g_object_get(G_OBJECT(playsink_), "volume", &gst_vol2, NULL);
            ADK_LOG_INFO(LOGTAG " The volume after is %f\n", gst_vol2);

            r = sd_bus_message_exit_container(m);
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
    ADK_LOG_INFO("%s, " LOGTAG " %s : %s", app_name_.c_str(), __func__, elem_name.c_str());
    int r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "{sv}");
    if (r < 0) {
        return r;
    }
    if (elem_name == adk::mediaplayerlib::kAudioSphere) {
        uint32_t topoid = 0;
        std::string uuid = adk::mediaplayerlib::kPAAudioSphereUUID;
        ADK_LOG_DEBUG(LOGTAG " Checking for the AudioSphere effect in DSP topologies");
        for (auto itr = PluginNameToElement.begin(); itr != PluginNameToElement.end(); ++itr) {
            // Checking if the Plugin name has prefix as "adsppostproc"
            if (itr->first.find(adk::mediaplayerlib::kADspPostProc) == 0) {
                g_object_get (G_OBJECT (itr->second), "TopologyId", &topoid, NULL);
                ADK_LOG_DEBUG(LOGTAG " checking DSP topology 0x%08x", topoid);
                for (auto it = dsp_topos_.begin(); it != dsp_topos_.end(); it++) {
                    if(topoid == it->topoid) {
                        ADK_LOG_DEBUG(LOGTAG " Checking for the effect list");
                        for (auto eff_it = it->effect_modules.begin(); eff_it != it->effect_modules.end(); eff_it++) {
                            if (!strcmp(uuid.c_str(), eff_it->uuid_str)) {
                                ADK_LOG_INFO(LOGTAG " AudioSphere effect matches");
                                elem_name = itr->first;
                            }
                        }
                    }
                }
            }
        }
    }

    for (;;) {
        r = sd_bus_message_enter_container(m, SD_BUS_TYPE_DICT_ENTRY, "sv");
        if (r <= 0) {
            break;
        }
        char *temp;
        std::string key;
        r = sd_bus_message_read_basic(m, 's', &temp);
        key = std::string(temp);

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
            case SD_BUS_TYPE_INT16:
                int16_t val_int16;
                r = sd_bus_message_read_basic(m, 'n', &val_int16);
                UpdateGstElemPropertyInt(elem_name, key, val_int16);
                break;
            case SD_BUS_TYPE_INT32:
                int32_t val_int32;
                r = sd_bus_message_read_basic(m, 'i', &val_int32);
                ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
                    val_int32);
                UpdateGstElemPropertyInt(elem_name, key, val_int32);
                break;
            case SD_BUS_TYPE_UINT16:
                uint16_t val_uint16;
                r = sd_bus_message_read_basic(m, 'q', &val_uint16);
                UpdateGstElemPropertyInt(elem_name, key, val_uint16);
                break;
            case SD_BUS_TYPE_UINT32:
                uint32_t val_uint32;
                r = sd_bus_message_read_basic(m, 'u', &val_uint32);
                UpdateGstElemPropertyInt(elem_name, key, val_uint32);
                break;
            case SD_BUS_TYPE_INT64:
                int64_t val_int64;
                r = sd_bus_message_read_basic(m, 'x', &val_int64);
                UpdateGstElemPropertyInt(elem_name, key, val_int64);
                break;
            case SD_BUS_TYPE_UINT64:
                uint64_t val_uint64;
                r = sd_bus_message_read_basic(m, 't', &val_uint64);
                UpdateGstElemPropertyInt(elem_name, key, val_uint64);
                break;
            case SD_BUS_TYPE_STRING:
                char *val_str;
                r = sd_bus_message_read_basic(m, 's', &val_str);
                //if (elem_name.compare(adk::mediaplayerlib::kMelodBin) == 0)
                UpdateGstElemPropertyChar(elem_name, key, val_str);
                //else
                //UpdateGstElemPropertyStr(elem_name, std::string(key), val_str);
                break;
            case SD_BUS_TYPE_DOUBLE:
                double val_double;
                r = sd_bus_message_read_basic(m, 'd', &val_double);
                UpdateGstElemPropertyInt(elem_name, key, val_double);
                break;
            case SD_BUS_TYPE_BOOLEAN:
                int32_t val_bool;
                r = sd_bus_message_read_basic(m, 'b', &val_bool);
                UpdateGstElemPropertyInt(elem_name, key, val_bool);
                break;
            case SD_BUS_TYPE_BYTE:
                uint8_t val_uint8;
                r = sd_bus_message_read_basic(m, 'y', &val_uint8);
#ifdef MELOD_DOLBY_PP_PLUGINS
                if((!is_live_src_) && (elem_name.compare("dap") == 0)  && (key.compare("Mode") == 0)){
                   ADK_LOG_INFO(LOGTAG " AVS volume will be updated\n");
                   UpdateVolumeRelatedPropsOnDapModeUpdate((int32_t)val_uint8);
                }
#endif
                UpdateGstElemPropertyInt(elem_name, key, val_uint8);
                break;
            default:
                // skip all messages of range type
                r = sd_bus_message_skip(m, NULL);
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
        __attribute__((cleanup(sd_bus_message_unrefp))) sd_bus_message *reply = nullptr;
        std::lock_guard<std::mutex> bus_lock(dbus_mutex_);
        r = sd_bus_call_method(d_bus,
            adk::mediaplayerlib::kAMServiceName,
            adk::mediaplayerlib::kAMEffectsControllerObjPath,
            adk::mediaplayerlib::kDbusPropIface,
            "Get",
            nullptr,
            &reply,
            "ss",
            adk::mediaplayerlib::kAMEffectsControllerIface,
            "SupportedEffects");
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
    return enabled_effects;
}

void MediaPlayerPrivate::InitPPElementWithSystemValue(std::string elem_name) {
    ADK_LOG_INFO("%s, " LOGTAG " %s for : %s", app_name_.c_str(), __func__, elem_name.c_str());
    if (d_bus) {
        if (pp_elem_dbus_params_map.find(elem_name) != pp_elem_dbus_params_map.end()) {
            auto params = pp_elem_dbus_params_map[elem_name];
            std::string obj_path = std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/";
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
#ifdef MELOD_DOLBY_PP_PLUGINS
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
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kMcdyn, m);
}

int MediaPlayerPrivate::NeuralXGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kNeuralX, m);
}

int MediaPlayerPrivate::OarGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kOar, m);
}

int MediaPlayerPrivate::AudioSphereGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    auto priv = (MediaPlayerPrivate *)userdata;
    const sd_bus_error *err;
    err = sd_bus_message_get_error(m);
    if (err) {
        int r = sd_bus_error_get_errno(err);
        return r;
    }
    return priv->HandlePropertyUpdateOnGstElement(adk::mediaplayerlib::kAudioSphere, m);
}

void MediaPlayerPrivate::InitPPsWithSystemValue() {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    //Initialize dap
    if (IsPPElementPresent(adk::mediaplayerlib::kDap)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kDap);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present", app_name_.c_str(), __func__,
            adk::mediaplayerlib::kDap);
    }

    //Initialize mcdyn
    if (IsPPElementPresent(adk::mediaplayerlib::kMcdyn)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kMcdyn);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present", app_name_.c_str(), __func__,
            adk::mediaplayerlib::kMcdyn);
    }

    //Initialize Soundx
    if (IsPPElementPresent(adk::mediaplayerlib::kSoundx)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kSoundx);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present", app_name_.c_str(), __func__,
            adk::mediaplayerlib::kSoundx);
    }

    //Initialize NeuralX
    if (IsPPElementPresent(adk::mediaplayerlib::kNeuralX)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kNeuralX);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present", app_name_.c_str(), __func__,
            adk::mediaplayerlib::kNeuralX);
    }

    //Initialize AudioSphere
    if (IsPPElementPresent(adk::mediaplayerlib::kADspPostProc)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kADspPostProc);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present", app_name_.c_str(), __func__,
            adk::mediaplayerlib::kADspPostProc);
    }

    //Initialize Melod
    if (IsPPElementPresent(adk::mediaplayerlib::kMelodBin)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kMelodBin);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present", app_name_.c_str(), __func__,
            adk::mediaplayerlib::kMelodBin);
    }

    //Initialize Oar
    /*if (IsPPElementPresent(adk::mediaplayerlib::kOar)) {
        InitPPElementWithSystemValue(adk::mediaplayerlib::kOar);
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s is not present",app_name_.c_str(), __func__,
            adk::mediaplayerlib::kOar);
    }*/
}
#endif

/**
 * Initializes the dbus connection needed for the communication with Pulse Audio.
 */
int MediaPlayerPrivate::PABusInit() {
    int r = sd_bus_new(&pa_d_bus);
    if (r < 0) {
        ADK_LOG_ERROR(LOGTAG "PA Address bus Creation Failed with %d - %s", r, strerror(-r));
        return r;
    }
    r = sd_bus_set_address(pa_d_bus, "unix:path=/var/run/pulse/dbus-socket");
    if (r < 0) {
        ADK_LOG_ERROR(LOGTAG "Set PA bus address Failed %d - %s", r, strerror(-r));
        sd_bus_unref(pa_d_bus);
        return r;
    }
    r = sd_bus_set_anonymous(pa_d_bus, 1);
    if (r < 0) {
        ADK_LOG_ERROR(LOGTAG "PA bus set anonymous Failed: %d - %s", r, strerror(-r));
        sd_bus_unref(pa_d_bus);
        return r;
    }
    r = sd_bus_start(pa_d_bus);
    if (r < 0) {
        ADK_LOG_ERROR(LOGTAG "Couldn't Start the PA Address Bus\n");
        sd_bus_unref(pa_d_bus);
        return r;
    }
    return 0;
}

int MediaPlayerPrivate::DBusInit() {
    int res;
    std::string rule("type='signal',sender='com.qualcomm.qti.adk.audiomanager',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'");
#ifdef PP_CONFIG_ENABLED
    std::string ppconfigrule("type='signal',sender='com.qualcomm.qti.adk.audiomanager',interface='org.freedesktop.DBus.ObjectManager',member='InterfacesAdded'");
#endif /* PP_CONFIG_ENABLED */

    effects_uuid_map = {
#ifdef MELOD_DOLBY_PP_PLUGINS
        {adk::mediaplayerlib::kMelodUuid, adk::mediaplayerlib::kMelodBin},
        {adk::mediaplayerlib::kDapUuid, adk::mediaplayerlib::kDap},
        {adk::mediaplayerlib::kSoundxUuid, adk::mediaplayerlib::kSoundx},
        {adk::mediaplayerlib::kMcdynamicsUuid, adk::mediaplayerlib::kMcdynamics},
        {adk::mediaplayerlib::kNeuralXUuid, adk::mediaplayerlib::kNeuralX},
        {adk::mediaplayerlib::kOarUuid, adk::mediaplayerlib::kOar},
        {adk::mediaplayerlib::kAudioSphereUuid, adk::mediaplayerlib::kADspPostProc}
#endif
    };

    pp_elem_dbus_params_map = {
#ifdef MELOD_DOLBY_PP_PLUGINS
        {adk::mediaplayerlib::kMelodBin,
            std::make_tuple(adk::mediaplayerlib::kMelodUuid, adk::mediaplayerlib::kAMMelodIface, &MediaPlayerPrivate::MelodGetAllCb)},
        {adk::mediaplayerlib::kDap,
            std::make_tuple(adk::mediaplayerlib::kDapUuid, adk::mediaplayerlib::kAMDapIface, &MediaPlayerPrivate::DapGetAllCb)},
        {adk::mediaplayerlib::kSoundx,
            std::make_tuple(adk::mediaplayerlib::kSoundxUuid, adk::mediaplayerlib::kAMSoundxIface, &MediaPlayerPrivate::SoundxGetAllCb)},
        {adk::mediaplayerlib::kMcdyn,
            std::make_tuple(adk::mediaplayerlib::kMcdynamicsUuid, adk::mediaplayerlib::kAMMcdynamicsIface, &MediaPlayerPrivate::McdynamicsGetAllCb)},
        {adk::mediaplayerlib::kNeuralX,
            std::make_tuple(adk::mediaplayerlib::kNeuralXUuid, adk::mediaplayerlib::kAMNeuralXIface, &MediaPlayerPrivate::NeuralXGetAllCb)},
        {adk::mediaplayerlib::kOar,
            std::make_tuple(adk::mediaplayerlib::kOarUuid, adk::mediaplayerlib::kAMOarIface, &MediaPlayerPrivate::OarGetAllCb)},
        {adk::mediaplayerlib::kADspPostProc,
            std::make_tuple(adk::mediaplayerlib::kAudioSphereUuid, adk::mediaplayerlib::kAMAudioSphereIface, &MediaPlayerPrivate::AudioSphereGetAllCb)}
#endif
    };

    do {
        // Connect to the user bus this time
        res = sd_bus_open_user(&d_bus);

        if (res < 0) {
            break;
        }

        GetActivePlayers();

        /// Add a match for properties changed for Volume and Mute property.
        res = sd_bus_add_match(d_bus, &vm_match_slot, rule.c_str(), MediaPlayerPrivate::PropertiesChangedCb, this);

        if (res < 0) {
            break;
        }

#ifdef PP_CONFIG_ENABLED
        if (stream_type_ != MediaPlayer::StreamType::ControlOnly) {
            /// If audio manager is available, try to get PP configuration information
            if (IsAudioManagerAvailable()) {
                // GetPPElementsList();
                // GetPPElementInfo("dap");
                // GetPPElementInfo("improper");
                ReadTopology();
            }

#if 1
            /// Add a match for pp configuration interface added indication
            res = sd_bus_add_match(d_bus, &ppconfig_match_slot, ppconfigrule.c_str(), MediaPlayerPrivate::PPConfigInterfaceAddedCb, this);
            if (res < 0) {
                break;
            }
#endif
        }
#endif /* PP_CONFIG_ENABLED */

        /// Take a well-known service name so that clients can find us
        if ((stream_type_ == MediaPlayer::StreamType::Music) || (stream_type_ == MediaPlayer::StreamType::ControlOnly)) {
            res = sd_bus_request_name(d_bus, ("org.mpris.MediaPlayer2." + app_name_).c_str(), 0);
            if (res < 0) {
                break;
            }
        }

        source_ = g_unix_fd_source_new(sd_bus_get_fd(d_bus), G_IO_IN);
        g_source_set_callback(source_, (GSourceFunc)MediaPlayerPrivate::ProcessDBusRequest, this, NULL);
        g_source_attach(source_, thread_main_context_);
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

#ifdef PP_CONFIG_ENABLED
        if (ppconfig_match_slot) {
            sd_bus_slot_unref(ppconfig_match_slot);
            ppconfig_match_slot = NULL;
        }
#endif /* PP_CONFIG_ENABLED */
    }
    if ((stream_type_ == MediaPlayer::StreamType::Music) || (stream_type_ == MediaPlayer::StreamType::ControlOnly)) {
        MPRISInit();
    }

    if (stream_type_ == MediaPlayer::StreamType::Music) {
        DbusMPLInit();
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

#ifdef PP_CONFIG_ENABLED
    if (ppconfig_match_slot) {
        sd_bus_slot_unref(ppconfig_match_slot);
        ppconfig_match_slot = NULL;
    }
#endif /* PP_CONFIG_ENABLED */

    if (d_bus) {
        sd_bus_flush_close_unref(d_bus);
        d_bus = NULL;
    }
    if (pa_d_bus) {
        sd_bus_flush_close_unref(pa_d_bus);
        pa_d_bus = NULL;
    }
}

gboolean MediaPlayerPrivate::ProcessDBusRequest(gint fd G_GNUC_UNUSED, GIOCondition cond G_GNUC_UNUSED, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    int r;
    {
        std::lock_guard<std::mutex> bus_lock(priv->dbus_mutex_);
        // Process requests
        r = sd_bus_process(priv->d_bus, NULL);
    }

    if (r < 0 && priv->onError) {
        priv->onError(MediaPlayer::ErrorType::GENERAL, strerror(-r), {});
    }

    return TRUE;
}

gboolean MediaPlayerPrivate::EmitSeekedSignalDelayed(MediaPlayerPrivate *priv) {
    std::lock_guard<std::mutex> lock(priv->idle_source_mutex_);
    if (priv->d_bus && priv->player_slot) {
        sd_bus_emit_signal(priv->d_bus, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player",
            "Seeked", "x", priv->seek_value_);
    }

    return FALSE;
}

gboolean MediaPlayerPrivate::EmitPropertyChangeSignalDelayed(MediaPlayerPrivate *priv) {
    std::lock_guard<std::mutex> lock(priv->idle_source_mutex_);
    if (priv->d_bus && priv->player_slot) {
        for (auto prop : priv->prop_list_) {
           sd_bus_emit_properties_changed(priv->d_bus, "/org/mpris/MediaPlayer2",
                "org.mpris.MediaPlayer2.Player", prop.c_str(), NULL);
        }
        priv->prop_list_.clear();
    }

    return FALSE;
}

void MediaPlayerPrivate::EmitSeekedSignal(int64_t value) {
    std::lock_guard<std::mutex> lock(idle_source_mutex_);
    seek_value_ = value;
    auto *idle_source = g_idle_source_new();
    g_source_set_callback(idle_source, (GSourceFunc)MediaPlayerPrivate::EmitSeekedSignalDelayed, this, NULL);
    g_source_attach(idle_source, thread_main_context_);
    g_source_unref(idle_source);
}

void MediaPlayerPrivate::EmitPropertyChangeSignal(std::string property) {
    std::lock_guard<std::mutex> lock(idle_source_mutex_);
    prop_list_.push_back(property);
    auto *idle_source = g_idle_source_new();
    g_source_set_callback(idle_source, (GSourceFunc)MediaPlayerPrivate::EmitPropertyChangeSignalDelayed, this, NULL);
    g_source_attach(idle_source, thread_main_context_);
    g_source_unref(idle_source);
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

        r = sd_bus_message_read_basic(m, 'b', &priv->mute_state_);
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
    return mute_state_;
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
    return volume_;
}

uint64_t MediaPlayerPrivate::ComputeTTPOffset(uint64_t mpldelay, bool get_params_from_am) {
    uint64_t ttp_offset;
    if (get_params_from_am) {
        GetLatencyPropsFromAm();
    }
    ttp_offset = delay_fields.pa_delay + mpldelay;
    ttp_offset = std::max(delay_fields.user_latency, ttp_offset);
    if (ttp_offset != delay_fields.ttp_offset) {
        ADK_LOG_INFO("%s, "LOGTAG " New TTPOffset is %"PRIu64, app_name_.c_str(), ttp_offset);
        delay_fields.ttp_offset = ttp_offset;
        if (onPlaybackLatencyChange) {
            onPlaybackLatencyChange(ttp_offset);
        }
#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
        EmitPropertyChangeSignal("TTPOffset");
#endif
        if(pulsedirectsink_) {
            g_object_set(G_OBJECT(pulsedirectsink_), "ts-offset", ttp_offset, NULL);
        }
    }
    return ttp_offset;
}

 void MediaPlayerPrivate::GetLatencyPropsFromAm() {
    __attribute__((cleanup(sd_bus_message_unrefp))) sd_bus_message *m = nullptr;
    __attribute__((cleanup(sd_bus_error_free))) sd_bus_error error = SD_BUS_ERROR_NULL;
    int r;
    uint64_t usr_delay, snk_grph_delay;
    std::lock_guard<std::mutex> bus_lock(dbus_mutex_);
    if (d_bus) {
        /* TODO: audio-manager gets blocked and times out here at time of its own MPL init.
        So a temporary workaround to not query latencies for it. This needs to be revisited
        after bt-manager implementation is complete
        */
#define AUDIO_MANAGER_BT_INSTANCE  "am_a2dp_sink"
        ADK_LOG_INFO(LOGTAG "%s %s",__func__, app_name_.c_str());
        if(app_name_ ==  AUDIO_MANAGER_BT_INSTANCE) {
            ADK_LOG_INFO(LOGTAG "Not querying PADelay and UerLatency for %s", app_name_.c_str());
            delay_fields.pa_delay = 12 * 1000;
            return;
        }
        r = sd_bus_get_property(d_bus, adk::mediaplayerlib::kAMServiceName,
            adk::mediaplayerlib::kAMDeviceControllerObjPath, adk::mediaplayerlib::kAMDeviceControllerIface,
            "PADelay", &error, &m, "t");
        if (r < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to get property PADelay %s", error.message);
            return;
        }
        r = sd_bus_message_read(m, "t", &snk_grph_delay);
        if (r < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to read PADelay");
            return;
        }
        sd_bus_error_free(&error);
        m = sd_bus_message_unref(m);
        r = sd_bus_get_property(d_bus, adk::mediaplayerlib::kAMServiceName,
            adk::mediaplayerlib::kAMDeviceControllerObjPath, adk::mediaplayerlib::kAMDeviceControllerIface,
            "UserLatency", &error, &m, "t");
        if (r < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to get property UserLatency %s", error.message);
            return;
        }
        r = sd_bus_message_read(m, "t", &usr_delay);
        if (r < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to read UserLatency");
            return;
        }
        if (delay_fields.user_latency != usr_delay) {
            delay_fields.user_latency = usr_delay;
        }
        if (delay_fields.pa_delay != snk_grph_delay) {
            delay_fields.pa_delay = snk_grph_delay;
        }
    }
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
    priv->volume_ = (volume < 0.0) ? 0.0 : (volume > 1.0) ? 1.0 : volume;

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

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::EmptyMelodBin() {
    ADK_LOG_INFO(LOGTAG "%s ", __func__);
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaudioconvertu32le")) {
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_audioconvert_u32le_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_audioconvert_u32le");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaudioconverts32le")) {
        gst_object_ref(melod_audioconvert_s32le_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_audioconvert_s32le_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_audioconvert_s32le");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodmultibanddrc")) {
        gst_object_ref(melod_drc_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_drc_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_drc");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaudioconvertmatrix")) {
        gst_object_ref(melod_audioconvert_matrix_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_audioconvert_matrix_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_audioconvert_matrix");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodmatrix")) {
        gst_object_ref(melod_matrix_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_matrix_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_matrix");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaudioconvertaround")) {
        gst_object_ref(melod_audioconvert_around_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_audioconvert_around_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_audioconvert_around");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaround")) {
        gst_object_ref(melod_around_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_around_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_around");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodaudioconvertbm")) {
        gst_object_ref(melod_audioconvert_bm_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_audioconvert_bm_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_audioconvert_bm");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodbassmanagement")) {
        gst_object_ref(melod_bassmanagement_);
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_bassmanagement_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melod_bassmanagement");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodcapsfilterformat")) {
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_capsfilter_format_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melodcapsfilterformat");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodcapsfiltermatrix")) {
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_capsfilter_matrix_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melodcapsfiltermatrix");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodcapsfilteraround")) {
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_capsfilter_around_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melodcapsfilteraround");
    }
    if (gst_bin_get_by_name(GST_BIN(melod_postproc_bin_), "melodcapsfilterbassmanagement")) {
        if (!gst_bin_remove(GST_BIN(melod_postproc_bin_), melod_capsfilter_bm_))
            ADK_LOG_WARNING(LOGTAG " failed to remove melodcapsfilterbassmanagement");
    }
}

void MediaPlayerPrivate::MelodLink() {
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s :: Line %d, started function", __func__, __LINE__);
    if (!melod_postproc_bin_) {
        ADK_LOG_ERROR(LOGTAG "melod_postproc_bin is null, returning");
        return;
    }
    GstPad *pad = NULL;
    GstCaps *i_caps_format, *i_caps_matrix, *i_caps_around, *i_caps_bm;
    int input_height_channels = 0;
    gchar *plugin_name;

    // empty the bin
    EmptyMelodBin();
    g_print("The channel count and channel mask initially in melodlink are %d and %0x respectively\n", channel_count_, channel_mask_);
    std::vector<GstElement *> elements_order;
    std::vector<GstAudioChannelPosition> position;
    position.resize(channel_count_);
    if (gst_audio_channel_positions_from_mask(channel_count_, channel_mask_, position.data()) < 0) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " %s :: Line %d, failed to get position from channel mask", __func__, __LINE__);
        ADK_LOG_ERROR(LOGTAG " %s failed to get position from channel mask", __func__);
        return;
    } else {
        g_print("got position from channel mask\n");
        for (int i = 0; i < channel_count_; i++) {
            g_print("The position is %d\n", position[i]);
        }
    }

    for (int i = 0; i < channel_count_; i++) {
        g_print("At %d The input height channels %d\n", i, input_height_channels);
        switch (position[i]) {
            case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_LEFT:
            case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_RIGHT:
            case GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_CENTER:
            case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_LEFT:
            case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_RIGHT:
            case GST_AUDIO_CHANNEL_POSITION_TOP_SIDE_LEFT:
            case GST_AUDIO_CHANNEL_POSITION_TOP_CENTER:
            case GST_AUDIO_CHANNEL_POSITION_TOP_REAR_CENTER:
            case GST_AUDIO_CHANNEL_POSITION_TOP_SIDE_RIGHT:
                g_print("The position of %dth channel is %d", i, position[i]);
                input_height_channels++;
                break;
            default:
                break;
        }
    }
    g_print("The input height channels initially is %d\n", input_height_channels);

    // if incoming format is "F32LE" and gstreamer 64 bit in use
    // converting F32LE->S32LE introduce noise in output to mitigate that
    // we convert F32LE->U32LE->S32LE
    // due to lack of check for 64 bit we are using "!is_live_src_" check
    // since at the time of writing this all except live source service uses
    // 64 bit gstreamer
    if ((g_strcmp0(format_, "F32LE") == 0) && !is_live_src_) {
        g_print(" The format is F32LE and the live source is not enabled\n");
        melod_audioconvert_u32le_ = gst_element_factory_make("audioconvert", "melodaudioconvertu32le");
        i_caps_format = gst_caps_new_simple("audio/x-raw",
            "format", G_TYPE_STRING, "U32LE",
            NULL);
        g_object_set(G_OBJECT(melod_capsfilter_format_), "caps", i_caps_format, NULL);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_u32le_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_capsfilter_format_);
        elements_order.push_back(melod_audioconvert_u32le_);
        elements_order.push_back(melod_capsfilter_format_);
    }

    // purpuse of melod_audioconvert_s32le is to negotiate format to "S32LE"
    if(gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_s32le_)){
        g_print("melod_audioconvert_s32le_ is added\n");
        elements_order.push_back(melod_audioconvert_s32le_);
    } else {
        g_print("melod_audioconvert_s32le_ is not  added\n");
    }

    if (melod_drc_) {
        g_print("%s:%d IS DRC present:%d\n", __func__,  __LINE__, disable_drc_);
        if (disable_drc_) {
            // In Regular Dolby Graph dont use DRC
            // DAP is handling the device volume
            ADK_LOG_DEBUG(LOGTAG " melod drc not being added in pipeline");
        } else {
            ADK_LOG_DEBUG(LOGTAG " melod drc being added in pipeline");
            gst_bin_add(GST_BIN(melod_postproc_bin_), melod_drc_);
            elements_order.push_back(melod_drc_);
        }
    }

    ADK_LOG_DEBUG(LOGTAG " CHANNEL_COUNT:%d, INPUT_HEIGHT_CHANNELs:%d, HW_CHANNEL_COUNT:%d, HW_HEIGHT_CHANNELS:%d \n",
        channel_count_, input_height_channels, hw_channel_count_, hw_height_channels_);
    if (melod_matrix_ && melod_audioconvert_matrix_ && (channel_count_ == 2) && (input_height_channels == 0) && (channel_count_ < (hw_channel_count_ - hw_height_channels_))) {
        g_print("melod matrix is present and channel count is 2, height channels are 0\n");
        i_caps_matrix = gst_caps_new_simple("audio/x-raw",
            "channels", G_TYPE_INT, (hw_channel_count_ - hw_height_channels_),
            //"channel-mask", G_TYPE_INT,0x1,
            "format", G_TYPE_STRING, "S32LE",
            "layout", G_TYPE_STRING, "interleaved",
            NULL);
        g_object_set(G_OBJECT(melod_capsfilter_matrix_), "caps", i_caps_matrix, NULL);
        ADK_LOG_INFO(LOGTAG " %s:%d channels %d", __func__, __LINE__, (hw_channel_count_ - hw_height_channels_));
        GValue v = G_VALUE_INIT;
        g_value_init(&v, GST_TYPE_ARRAY);  // empty matrix gives (truncated) identity matrix for "mix-matrix"
        g_object_set_property(G_OBJECT(melod_audioconvert_matrix_), "mix-matrix", &v);
        g_value_unset(&v);

        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_matrix_);
        elements_order.push_back(melod_audioconvert_matrix_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_capsfilter_matrix_);
        elements_order.push_back(melod_capsfilter_matrix_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_matrix_);
        elements_order.push_back(melod_matrix_);
    } else if (melod_around_ && melod_audioconvert_around_ && (channel_count_ <= 8) && (input_height_channels == 0) && (channel_count_ > (hw_channel_count_ - hw_height_channels_))) {
        g_print("melod around is present and channel count is <=8, input height channels are 0\n");
        g_print("Melod around will be added\n");
        g_print("The inpout height channel is %d, hw channel count is %d and the hw height channels are %d", input_height_channels, hw_channel_count_, hw_height_channels_);
        i_caps_around = gst_caps_new_simple("audio/x-raw",
            "channels", G_TYPE_INT, (hw_channel_count_ - hw_height_channels_),
            //"channel-mask", G_TYPE_INT,0x1,
            "format", G_TYPE_STRING, "S32LE",
            "layout", G_TYPE_STRING, "interleaved",
            NULL);
        g_object_set(G_OBJECT(melod_capsfilter_around_), "caps", i_caps_around, NULL);
        ADK_LOG_INFO(LOGTAG " channels %d", (hw_channel_count_ - hw_height_channels_));
        GValue v = G_VALUE_INIT;
        g_value_init(&v, GST_TYPE_ARRAY);  // empty matrix gives (truncated) identity matrix for "mix-matrix"
        g_object_set_property(G_OBJECT(melod_audioconvert_around_), "mix-matrix", &v);
        g_value_unset(&v);

        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_around_);
        elements_order.push_back(melod_around_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_around_);
        elements_order.push_back(melod_audioconvert_around_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_capsfilter_around_);
        elements_order.push_back(melod_capsfilter_around_);
        } else if (melod_stereo_virtualization_ && melod_matrix_ && melod_audioconvert_matrix_ && melod_around_ 
            && melod_audioconvert_around_ && (channel_count_ == 2) && (input_height_channels == 0) && 
            (channel_count_ == (hw_channel_count_ - hw_height_channels_))) {
        g_print("Melod around and melod matrix both will be added\n");
        i_caps_matrix = gst_caps_new_simple("audio/x-raw",
            "channels", G_TYPE_INT, 6,
            //"channel-mask", G_TYPE_INT,0x1,
            "format", G_TYPE_STRING, "S32LE",
            "layout", G_TYPE_STRING, "interleaved",
            NULL);
        g_object_set(G_OBJECT(melod_capsfilter_matrix_), "caps", i_caps_matrix, NULL);
        GValue v = G_VALUE_INIT;
        g_value_init(&v, GST_TYPE_ARRAY);  // empty matrix gives (truncated) identity matrix for "mix-matrix"
        g_object_set_property(G_OBJECT(melod_audioconvert_matrix_), "mix-matrix", &v);
        g_value_unset(&v);

        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_matrix_);
        elements_order.push_back(melod_audioconvert_matrix_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_capsfilter_matrix_);
        elements_order.push_back(melod_capsfilter_matrix_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_matrix_);
        elements_order.push_back(melod_matrix_);

        i_caps_around = gst_caps_new_simple("audio/x-raw",
            "channels", G_TYPE_INT, (hw_channel_count_ - hw_height_channels_),
            //"channel-mask", G_TYPE_INT,0x1,
            "format", G_TYPE_STRING, "S32LE",
            "layout", G_TYPE_STRING, "interleaved",
            NULL);
        g_object_set(G_OBJECT(melod_capsfilter_around_), "caps", i_caps_around, NULL);
        v = G_VALUE_INIT;
        g_value_init(&v, GST_TYPE_ARRAY);  // empty matrix gives (truncated) identity matrix for "mix-matrix"
        g_object_set_property(G_OBJECT(melod_audioconvert_around_), "mix-matrix", &v);
        g_value_unset(&v);

        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_around_);
        elements_order.push_back(melod_around_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_around_);
        elements_order.push_back(melod_audioconvert_around_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_capsfilter_around_);
        elements_order.push_back(melod_capsfilter_around_);
    }

    std::string channel_str, key;
    g_print(" Channal vector from db is:\n");
    for (auto i = channel_string_.begin(); i != channel_string_.end(); ++i)
        std::cout << *i << "\t";
    g_print("\n");

    guint64 channel_mask = GetChannelMaskFromChannelMap(hw_channel_count_, channel_string_);
    ADK_LOG_DEBUG(" The hw channel count at end is %d\n", hw_channel_count_);
    ADK_LOG_DEBUG(" The channel mask from calculation is %0x\n", channel_mask);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "channel mask before returning= %0x", channel_mask);

    if (melod_bassmanagement_ && melod_audioconvert_bm_ && is_melod_bm_present_) {
        g_print("Melod BassManagement will be added\n");
        i_caps_bm = gst_caps_new_simple("audio/x-raw",
            "channels", G_TYPE_INT, hw_channel_count_,
            "channel-mask", GST_TYPE_BITMASK, channel_mask,
            "format", G_TYPE_STRING, "S32LE",
            "layout", G_TYPE_STRING, "interleaved",
            NULL);
        g_object_set(G_OBJECT(melod_capsfilter_bm_), "caps", i_caps_bm, NULL);
        GValue v = G_VALUE_INIT;
        g_value_init(&v, GST_TYPE_ARRAY);  // empty matrix gives (truncated) identity matrix for "mix-matrix"
        g_object_set_property(G_OBJECT(melod_audioconvert_bm_), "mix-matrix", &v);
        g_value_unset(&v);

        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_audioconvert_bm_);
        elements_order.push_back(melod_audioconvert_bm_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_capsfilter_bm_);
        elements_order.push_back(melod_capsfilter_bm_);
        gst_bin_add(GST_BIN(melod_postproc_bin_), melod_bassmanagement_);
        elements_order.push_back(melod_bassmanagement_);
    }

    // melod link elements
    GstElement *melod_current;
    if (elements_order.size() == 0) {
        g_printerr("melod post proc bin is empty\n");
        return;
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "melod post proc bin has %d elements\n", elements_order.size());
    ADK_LOG_DEBUG(LOGTAG "melod post proc bin has %d elements\n", elements_order.size());
    ADK_LOG_INFO(LOGTAG "The elements in melod bin are\n");
    for (auto ele1 = elements_order.begin(); ele1 != elements_order.end(); ++ele1) {
        g_object_get(G_OBJECT(*ele1), "name", &plugin_name, NULL);
        g_print("%s\t", plugin_name);
    }
    pad = gst_element_get_static_pad(elements_order[0], "sink");
    gst_ghost_pad_set_target(GST_GHOST_PAD_CAST(melod_bin_sink_pad_), pad);
    gst_pad_set_active(melod_bin_sink_pad_, TRUE);
    gst_object_unref(pad);
    const gchar *name1;
    const gchar *name2;
    for (auto ele1 = elements_order.begin(); ele1 != elements_order.end(); ++ele1) {
        g_object_get(G_OBJECT(*ele1), "name", &name1, NULL);
        std::unique_ptr<const gchar, gcharFree> name1_ptr {name1};
        if (elements_order.end() == (ele1 + 1)) {
            break;
        }
        g_object_get(G_OBJECT(*(ele1 + 1)), "name", &name2, NULL);
        std::unique_ptr<const gchar, gcharFree> name2_ptr {name2};
        if (!gst_element_link(*ele1, *(ele1 + 1))) {
            ADK_LOG_ERROR(LOGTAG "%s and %s were not linked\n", name1, name2);
            return;
        } else {
            ADK_LOG_INFO(LOGTAG "%s and %s were linked\n", name1, name2);
        }
    }
    g_object_get(G_OBJECT(elements_order.back()), "name", &name1, NULL);
    ADK_LOG_INFO(LOGTAG "%s is the last element\n", name1);

    /* set melod_postproc_bin ghost sink pads to actual element pad */
    pad = gst_element_get_static_pad(elements_order.back(), "src");
    gst_ghost_pad_set_target(GST_GHOST_PAD_CAST(melod_bin_src_pad_), pad);
    gst_pad_set_active(melod_bin_src_pad_, TRUE);
    gst_object_unref(pad);

    if(!disable_drc_){
        g_print("DRC is not disabled\n");
        if(is_live_src_){
            if(cur_stream_type_ == GST_STREAM_TYPE_ENCODED && cur_codec_type_ != GST_CODEC_TYPE_DTSX && cur_codec_type_ != GST_CODEC_TYPE_DTS_CD){
                ADK_LOG_INFO(LOGTAG " The current codec is dolby\n");
                am_melod_props_.drc.ref_level = dolby_drc_reference_level_; // tuned value for dolby extended graph volume normalization obtained from db
            } else if((cur_codec_type_ == GST_CODEC_TYPE_DTSX && cur_stream_type_ == GST_STREAM_TYPE_ENCODED) ||
                (cur_codec_type_ == GST_CODEC_TYPE_DTS_CD && cur_stream_type_ == GST_STREAM_TYPE_DTS_CD)){
                ADK_LOG_INFO(LOGTAG " The current codec is DTS\n");
                am_melod_props_.drc.ref_level = dts_drc_reference_level_; // read tuned value for DTS stream volume normalization obtained from db
            } else if(cur_stream_type_ == GST_STREAM_TYPE_PCM){
                ADK_LOG_INFO(LOGTAG " The current stream is PCM\n");
                am_melod_props_.drc.ref_level = pcm_drc_reference_level_; //tuned value for PCM stream volume normalization obtained from db
            }
        }
        ADK_LOG_DEBUG(LOGTAG " %s:%d The new reference value is %d\n", __func__, __LINE__, am_melod_props_.drc.ref_level);
    }
    // initialize melod plugins
    MelodInit();
    gst_element_sync_state_with_parent(melod_postproc_bin_);
}

void MediaPlayerPrivate::CreateMelodPostprocBin() {
    ADK_LOG_INFO(LOGTAG "%s ", __func__);

    std::string key, channel_str;
    int i = 0;
    audiomanager_config_ = adk::config::Config::Create("/data/adk.audiomanager.db");
    if(audiomanager_config_ == nullptr) {
        ADK_LOG_ERROR("%s, Unable to load DB file, retrying", __func__);
        for (int i=0; i<10; i++) {
            audiomanager_config_ = adk::config::Config::Create("/data/adk.audiomanager.db");
            if (audiomanager_config_ == nullptr) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            } else {
                ADK_LOG_INFO("%s, able to load DB file", __func__);
                break;
            }
        }
    }
    if(audiomanager_config_){
        if (audiomanager_config_->Read(&hw_channel_count_, "audio.manager.zone1.profile_1.ch_cnt")) {
            for (int i = 0; (i < hw_channel_count_) && (i < 12); i++) {
                key = "audio.manager.zone1.profile_1.ch_list." + std::to_string(i) + ".ch_label";
                audiomanager_config_->Read(&channel_str, key);
                channel_string_.push_back(channel_str);
            }
        } else {
            ADK_LOG_WARNING(LOGTAG "Reading database has failed, so falling back to default 5.1.2(8 channels)\n");
            hw_channel_count_ = 8;
            // array of default channels
            std::string default_channels[] = {"front-left", "front-right", "front-center", "lfe",
                "side-left", "side-right", "top-front-left", "top-front-right"};
            // Assign vector with a string array
            channel_string_.assign(default_channels, default_channels + sizeof(default_channels)/sizeof(default_channels[0]));
        }
    } else {
        ADK_LOG_WARNING(LOGTAG "Reading database has failed, so falling back to default 5.1.2(8 channels)\n");
        hw_channel_count_ = 8;
        // array of default channels
        std::string default_channels[] = {"front-left", "front-right", "front-center", "lfe",
            "side-left", "side-right", "top-front-left", "top-front-right"};
        // Assign vector with a string array
        channel_string_.assign(default_channels, default_channels + sizeof(default_channels)/sizeof(default_channels[0]));
    }
    g_print("The hw channel count is %d\n", hw_channel_count_);
    g_print("channel string size %d and channels from db are\n", channel_string_.size());
    for (auto ele1 = channel_string_.begin(); ele1 != channel_string_.end(); ++ele1) {
        std::cout << *ele1 << "\t";
    }
    g_print("\n");

    melod_postproc_bin_ = gst_bin_new("melod_postproc_bin");
    if (!melod_postproc_bin_) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "Failed to create melod_postproc_bin");
        ADK_LOG_ERROR(LOGTAG "Failed to create melod_postproc_bin");
        return;
    }

    g_object_ref_sink(melod_postproc_bin_);

    melod_drc_ = gst_element_factory_make("melodmultibanddrc", "melodmultibanddrc");
    melod_matrix_ = gst_element_factory_make("melodmatrix", "melodmatrix");
    melod_around_ = gst_element_factory_make("melodaround", "melodaround");
    melod_bassmanagement_ = gst_element_factory_make("melodbassmanagement", "melodbassmanagement");

    melod_audioconvert_s32le_ = gst_element_factory_make("audioconvert", "melodaudioconverts32le");
    melod_audioconvert_matrix_ = gst_element_factory_make("audioconvert", "melodaudioconvertmatrix");
    melod_audioconvert_around_ = gst_element_factory_make("audioconvert", "melodaudioconvertaround");
    melod_audioconvert_bm_ = gst_element_factory_make("audioconvert", "melodaudioconvertbm");

    melod_capsfilter_format_ = gst_element_factory_make("capsfilter", "melodcapsfilterformat");
    melod_capsfilter_matrix_ = gst_element_factory_make("capsfilter", "melodcapsfiltermatrix");
    melod_capsfilter_around_ = gst_element_factory_make("capsfilter", "melodcapsfilteraround");
    melod_capsfilter_bm_ = gst_element_factory_make("capsfilter", "melodcapsfilterbassmanagement");

    PluginNameToElement.insert({adk::mediaplayerlib::kMelodBin, melod_postproc_bin_});
    PluginNameToElement.insert({adk::mediaplayerlib::kMelodMultibandDrc, melod_drc_});
    PluginNameToElement.insert({adk::mediaplayerlib::kMelodMatrix, melod_matrix_});
    PluginNameToElement.insert({adk::mediaplayerlib::kMelodAround, melod_around_});
    PluginNameToElement.insert({adk::mediaplayerlib::kMelodBassManagement, melod_bassmanagement_});

    if ((melod_drc_ && melod_audioconvert_s32le_) ||
     (melod_matrix_ && melod_audioconvert_matrix_) ||
     (melod_around_ && melod_audioconvert_around_) ||
     (melod_bassmanagement_ && melod_audioconvert_bm_)) {
        melod_bin_sink_pad_ = gst_ghost_pad_new_no_target("sink", GST_PAD_SINK);
        if (!gst_element_add_pad(melod_postproc_bin_, melod_bin_sink_pad_)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "adding melod_bin_sink_pad failed");
            ADK_LOG_ERROR(LOGTAG "adding melod_bin_sink_pad failed");
        } else {
            g_print("added melod_bin_sink_pad\n");
        }

        melod_bin_src_pad_ = gst_ghost_pad_new_no_target("src", GST_PAD_SRC);
        if (!gst_element_add_pad(melod_postproc_bin_, melod_bin_src_pad_)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "adding melod_bin_src_pad failed");
            ADK_LOG_ERROR(LOGTAG "adding melod_bin_src_pad failed");
        } else {
            g_print("added melod_bin_src_pad\n");
        }

        // elements are linked after PadAdded() callback calls MelodLink()
        // MelodInit() is called from MelodLink()
        channel_position_.resize(hw_channel_count_);
        hw_height_channels_ = 0;
        // for (int i = 0; (i < hw_channel_count_) && (i < 12); i++) {
            // key = "audio.manager.zone1.profile_1.ch_list." + std::to_string(i) + ".ch_label";
            // audiomanager_config_->Read(&channel_str, key);
        for (auto it = channel_string_.begin(); it != channel_string_.end(); ++it) {
            int index = std::distance(channel_string_.begin(), it);
            if(index > hw_channel_count_ || index > 12)
                break;
            channel_position_[i] = StrToCHID(*it);
            i++;
            // std::cout << "STRING from db is" << *it << "\n";
            g_print("STRING from db is %s\n", it->c_str());
            std::string ch_str = *it;
            if (ch_str.find("top-") != std::string::npos) {
                g_print("Height channel\n");
                hw_height_channels_++;
            }
        }
        g_print(" Height Channels from db is: %d\n", hw_height_channels_);
        g_print("Channel position from db:\n");
        for(auto ele1 = channel_position_.begin(); ele1 != channel_position_.end(); ++ele1){
            g_print("%u\n", *ele1);
        }
        g_print("\n");
        return;
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "melod plugins not found! melod post processing is disabled");
    ADK_LOG_ERROR(LOGTAG "melod plugins not found! melod post processing is disabled");
    g_object_unref(melod_postproc_bin_);
    gst_object_unref(melod_postproc_bin_);
    if (melod_postproc_bin_) {
        melod_postproc_bin_ = NULL;
    }
    return;
}

#endif //MELOD_DOLBY_PP_PLUGINS

#ifdef PP_CONFIG_ENABLED
//PP Elemenet and topology configuration related
std::string SdBusGetString(sd_bus_message *msg) {
    char *s;
    if (sd_bus_message_read_basic(msg, SD_BUS_TYPE_STRING, &s) < 0) {
        return {};
    }
    return std::string{s};
}

std::string SdBusGetStringFromVariant(sd_bus_message *msg) {
    int r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_VARIANT,
        dbus_type_to_str<SD_BUS_TYPE_STRING>::value);

    if (r < 0) {
        return {};
    }
    std::string s = SdBusGetString(msg);
    sd_bus_message_exit_container(msg);
    return s;
}

uint16_t SdBusGetUint16(sd_bus_message *msg) {
    uint16_t i = 0;
    sd_bus_message_read_basic(msg, SD_BUS_TYPE_UINT16, &i);
    return i;
}

uint16_t SdBusGetUint16FromVariant(sd_bus_message *msg) {
    int r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_VARIANT,
        dbus_type_to_str<SD_BUS_TYPE_UINT16>::value);
    if (r < 0) {
        return 0;
    }
    uint16_t i = SdBusGetUint16(msg);
    sd_bus_message_exit_container(msg);
    return i;
}

bool MediaPlayerPrivate::IsAudioManagerAvailable() {
    char **names = NULL;
    bool ret = false;

    /* read current list of available services */
    std::lock_guard<std::mutex> bus_lock(dbus_mutex_);
    int r = sd_bus_list_names(d_bus,
        &names, NULL);
    if (r < 0) {
        g_print("sd_bus_list_names failed : %d - %s", -r, strerror(-r));
    } else {
        char **temp = names;
        while (*temp) {
            if (strcmp(*temp, adk::mediaplayerlib::kAMServiceName) == 0) {
                ret = true;
            }
            free(*temp);
            temp++;
        }
        free(names);
    }

    g_print("Audio manager is %s\n", (ret) ? "available" : "not available");
    return ret;
}

#if 1
int MediaPlayerPrivate::HandlePPInterfaceAddedSignal(sd_bus_message *msg, std::string elem_name,
    std::string interface_name) {
    ADK_LOG_INFO("%s, " LOGTAG " %s from %s object path", app_name_.c_str(), __func__,
        elem_name.c_str());

    int r = sd_bus_message_enter_container(msg, 'a', "{sa{sv}}");
    if (r < 0) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s Array parsing err: %d - %s\n",
            app_name_.c_str(), __func__, -r, strerror(-r));
        return r;
    }
    for (;;) {
        r = sd_bus_message_enter_container(msg, 'e', "sa{sv}");
        // Parse error
        if (r < 0) {
            ADK_LOG_ERROR("%s, " LOGTAG " %s Unable to enter dict: %d - %s\n",
                app_name_.c_str(), __func__, -r, strerror(-r));
            break;
        }

        // End of array
        if (r == 0) {
            break;
        }

        const char *iface = NULL;
        r = sd_bus_message_read(msg, "s", &iface);
        if (r < 0) {
            ADK_LOG_ERROR("%s, " LOGTAG " %s Interface name parsing err: %d - %s\n",
                app_name_.c_str(), __func__, -r, strerror(-r));
            return r;
        }

        if (std::string(iface) == interface_name) {
            ADK_LOG_INFO("%s, " LOGTAG " %s received interfaces added signal for %s interface",
                app_name_.c_str(), __func__, elem_name.c_str());
            if (IsPPElementPresent(elem_name)) {
                return HandlePropertyUpdateOnGstElement(elem_name, msg);
            } else {
                ADK_LOG_INFO("%s, " LOGTAG " %s %s is not present",
                    app_name_.c_str(), __func__, elem_name.c_str());
                sd_bus_message_skip(msg, "a{sv}");
            }
        } else {
            sd_bus_message_skip(msg, "a{sv}");
        }
        sd_bus_message_exit_container(msg);  // exit dict entry
    }
    sd_bus_message_exit_container(msg);  // exit array container
    return r;
}

int MediaPlayerPrivate::PPConfigInterfaceAddedCb(
    sd_bus_message *msg, void *userdata, sd_bus_error *err) {
    auto priv = (MediaPlayerPrivate *)userdata;

    const char *object_path = NULL;
    int r = sd_bus_message_read(msg, "o", &object_path);
    if (r < 0) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s Object path parsing err: %d - %s\n",
            priv->app_name_.c_str(), __func__, -r, strerror(-r));
        return r;
    }

    ADK_LOG_INFO("%s, " LOGTAG " %s, object path is : %s", priv->app_name_.c_str(), __func__,
        object_path);
#ifdef MELOD_DOLBY_PP_PLUGINS

    if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMPPConfigurationObjPath)) {
        /* Possible start / restart of audio manager, re-initialize pp configuration */
        // GetPPElementsList();
        // GetPPElementInfo("dap");
        // GetPPElementInfo("improper");
        /*TODO: This check is added to avoid reading topology twice as we don't know
         * side effects of reading topology twice. In future better to avoid this condition */
        if (!priv->is_pp_topology_read) {
            ADK_LOG_INFO("%s, " LOGTAG " %s, Reading PP Topology", priv->app_name_.c_str(),
                __func__);
            priv->ReadTopology();
        } else {
            ADK_LOG_INFO("%s, " LOGTAG " %s, PP Topology is already read", priv->app_name_.c_str(),
                __func__);
        }
    } else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" + std::string(adk::mediaplayerlib::kDapUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kDap,
            adk::mediaplayerlib::kAMDapIface);
    } else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" + std::string(adk::mediaplayerlib::kMcdynamicsUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kMcdyn,
            adk::mediaplayerlib::kAMMcdynamicsIface);
    } else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" + std::string(adk::mediaplayerlib::kSoundxUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kSoundx,
            adk::mediaplayerlib::kAMSoundxIface);
    } else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" + std::string(adk::mediaplayerlib::kNeuralXUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kNeuralX,
            adk::mediaplayerlib::kAMNeuralXIface);
    } else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" + std::string(adk::mediaplayerlib::kMelodUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kMelodBin,
            adk::mediaplayerlib::kAMMelodIface);
    } /*else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" +
        std::string(adk::mediaplayerlib::kOarUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kOar,
            adk::mediaplayerlib::kAMOarIface);
    }*/ else if (std::string(object_path) == std::string(adk::mediaplayerlib::kAMEffectsControllerObjPath) + "/" + std::string(adk::mediaplayerlib::kAudioSphereUuid)) {
        return priv->HandlePPInterfaceAddedSignal(msg, adk::mediaplayerlib::kADspPostProc,
            adk::mediaplayerlib::kAMAudioSphereIface);
    } else
#endif
    {
        //obj path not of interest, hence skip processing
        sd_bus_message_skip(msg, "a{sa{sv}}");
    }

    return 0;
}
#endif

PPElement MediaPlayerPrivate::ProcessPPElementInfo(sd_bus_message *msg) {
    PPElement pp_info;

    int r = sd_bus_message_has_signature(msg, dbus_type_to_str<SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("Signature mismatch err: %d - %s", -r, strerror(-r));
        return pp_info;
    }

    r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_ARRAY,
        dbus_type_to_str<SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("parsing err: %d - %s", -r, strerror(-r));
        return pp_info;
    }

    for (;;) {
        r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_DICT_ENTRY,
            dbus_type_to_str<SD_BUS_TYPE_STRING, SD_BUS_TYPE_VARIANT>::value);

        // Parse error
        if (r < 0) {
            g_print("parsing err: %d - %s", -r, strerror(-r));
            break;
        }

        // end of array
        if (r == 0) {
            break;
        }

        std::string key = SdBusGetString(msg);
        if (key == "type") {
            pp_info.type = SdBusGetUint16FromVariant(msg);
        } else if (key == "topology_id") {
            pp_info.module_id = SdBusGetStringFromVariant(msg);
        } else {
            sd_bus_message_skip(msg, dbus_type_to_str<SD_BUS_TYPE_VARIANT>::value);
        }
        sd_bus_message_exit_container(msg);  // exit dict entry
    }
    sd_bus_message_exit_container(msg);  // exit array container
    return pp_info;
}

void DisplayPPElement(PPElement pp_info) {
    g_print("PPElement %s is %s based and has %s module id\n",
        pp_info.name.c_str(),
        (pp_info.type == 0) ? "ARM" : "DSP",
        (pp_info.type == 0) ? "Invalid" : pp_info.module_id.c_str());
}

void DisplayPPTopology(PPTopology pp_info) {
    g_print("For %s codec, element list\n", pp_info.codec.c_str());
    for (auto iter = pp_info.elements.begin(); iter != pp_info.elements.end(); ++iter) {
        DisplayPPElement(*iter);
    }
}

void MediaPlayerPrivate::ReadTopology() {
    /* read pp list and fill the topology */
    sd_bus_message *m = NULL;
    int r = sd_bus_call_method(d_bus,
        adk::mediaplayerlib::kAMServiceName,
        adk::mediaplayerlib::kAMPPConfigurationObjPath,
        adk::mediaplayerlib::kAMPPConfigurationInterface,
        "AvailablePPTopologies",
        NULL,
        &m,
        NULL);
    if (r < 0) {
        ADK_LOG_INFO(LOGTAG " %s, AvailablePPTopologies method call failed : %d - %s",
            __func__, -r, strerror(-r));
    } else {
        ADK_LOG_INFO(LOGTAG " %s, AvailablePPTopologies method call success", __func__);
        std::list<PPTopology> topos = ProcessPPTopologyList(m);
        for (auto iter = topos.begin(); iter != topos.end(); ++iter) {
            CodecPlugin cp;
            cp.codec_name = iter->codec;

            //for live source players which are having DisableDecoder flag,
            //only considering topology with codec type "others" and
            //for other live source players, considering all codecs topologies.
            //Currently BT player only using DisableDecoder flag as of now.
            if( (player_flags_ & MediaPlayer::Flags::EnableLiveSource)
                && (player_flags_ & MediaPlayer::Flags::DisableDecoder)) {
                if (cp.codec_name != "Others") {
                    ADK_LOG_INFO(LOGTAG " Skip the codec %s topology \n", cp.codec_name.c_str());
                    continue;
                }
            }
            // For non-livesource players
            if ( !(player_flags_ & MediaPlayer::Flags::EnableLiveSource) ) {
                if ( app_name_ == "VoiceUI-QTI-AudioMediaPlayer"
                    || app_name_ == "mediaplayer-cli"
                    || app_name_ == "AllPlay") {
                    // Do not create entry in CodecPluginVector except for "Others"
                    if (cp.codec_name != "Others") {
                        ADK_LOG_INFO("%s, " LOGTAG " %s: Skip PP for the codec %s topology \n",
                            app_name_.c_str(), __func__, cp.codec_name.c_str());
                        continue;
                    }
                } else {
                    // Skip PP for all codecs for other non-LSS players
                    ADK_LOG_INFO("%s, " LOGTAG " %s: Skip PP for the codec %s topology \n",
                        app_name_.c_str(), __func__, cp.codec_name.c_str());
                    continue;
                }
            }
            g_print("For Codec:%s, the plugins available are\n", cp.codec_name.c_str());
            for (auto iter1 = iter->elements.begin(); iter1 != iter->elements.end(); ++iter1) {
                PPPlugins pp;
                uint32_t topoId = -1;
                if (iter1->type == 1) {
                    topoId = std::stoul (iter1->module_id, nullptr, 0);
                }
                if ((iter1->name.find("adsppostproc")) != std::string::npos) {
                    /* Adding the necessary elements for AudioSphere topology */
                    //add audioconvert and capsfilter to all effects of adsppostproc
                    pp.factoryname = "audioconvert";
                    pp.plugin_name = "audioconvert_" + iter1->name;
                    cp.PPPluginVector.push_back(pp);
                    PluginNameToElement.insert({pp.plugin_name, NULL});

                    pp.factoryname = "capsfilter";
                    pp.plugin_name = "capsfilter_" + iter1->name;
                    cp.PPPluginVector.push_back(pp);
                    PluginNameToElement.insert({pp.plugin_name, NULL});

                    pp.plugin_name = iter1->name;
                    pp.factoryname = "adsppostproc";
                    PluginNameToElement.insert({pp.plugin_name, NULL});
                } else if (((iter1->name.find("drift")) != std::string::npos) &&
                             !(player_flags_ & MediaPlayer::Flags::Timestamp) &&
                             !(player_flags_ & MediaPlayer::Flags::EnableLiveSource)) {
                    ADK_LOG_DEBUG(LOGTAG " Timestamp flag is not enabled so skipping drift");
                    continue;
                }
                else {
                    pp.plugin_name = pp.factoryname = iter1->name;
                }
                pp.topologyId = topoId;
                ADK_LOG_DEBUG(LOGTAG " plugin_name: %s module_id: %s", iter1->name.c_str(), iter1->module_id.c_str());

                //pp.topologyId = std::stoi((*iter1).module_id);
                //pp.topologyId = (*iter).module_id;
                cp.PPPluginVector.push_back(pp);
                g_print("%s\t", pp.plugin_name.c_str());
            }
            g_print("\n");
            codec_topology_.CodecPluginVector.push_back(cp);
        }
        is_pp_topology_read = true;
        if(!CreatePPTopologyElements()) {
            ADK_LOG_ERROR("%s, " LOGTAG "Failed to create PP topology elements", app_name_.c_str());
        }
    }
    sd_bus_message_unref(m);
}

void MediaPlayerPrivate::ParseDbusReplyDSPTopologies(sd_bus_message *reply) {
    int r;
    uint32_t num_topos;
    ADK_LOG_INFO(LOGTAG " signature of the message %s", sd_bus_message_get_signature(reply, TRUE));
    r = sd_bus_message_has_signature(reply, "ua(suua(s(uqqqay)))");
    if (r < 0) {
        ADK_LOG_ERROR(LOGTAG " reply doesn't have proper signature");
        return;
    }
    r = sd_bus_message_read(reply, "u", &num_topos);
    if (r < 0) {
        ADK_LOG_INFO("%s, " LOGTAG " %s sd_bus_message_read failed %d", app_name_.c_str(), __func__, r);
    } else {
        ADK_LOG_INFO(LOGTAG " number of DSP SupportedTopologies %d", num_topos);
    }
    r = sd_bus_message_enter_container(reply, SD_BUS_TYPE_ARRAY, "(suua(s(uqqqay)))"); /* Topology list */
    if (r < 0) {
        ADK_LOG_ERROR(LOGTAG " not able to enter topology array container");
        return;
    }
    for (;;) {
        struct DSPTopology topo;
        r = sd_bus_message_enter_container(reply, SD_BUS_TYPE_STRUCT, "suua(s(uqqqay))"); /* Topology info struct */
        if (r <= 0) {
            ADK_LOG_INFO(LOGTAG " end of topology list r:%d", r);
            break;
        }
        sd_bus_message_read(reply, "suu", &topo.topo_name, &topo.topoid, &topo.app_type);
        ADK_LOG_INFO(LOGTAG " topology name: %s", topo.topo_name);
        ADK_LOG_INFO(LOGTAG " TopologyId: %u AppType:%u", topo.topoid, topo.app_type);
        r = sd_bus_message_enter_container(reply, SD_BUS_TYPE_ARRAY, "(s(uqqqay))"); /* Effect module list */
        if (r <= 0) {
            ADK_LOG_ERROR(LOGTAG " not able to enter effect module array container r:%d", r);
            sd_bus_message_exit_container(reply); /* Topology info struct */
            break;
        }
        for (;;) {
            struct DSPEffectModule module;
            uint8_t *uuid_5;
            size_t length;
            r = sd_bus_message_enter_container(reply, SD_BUS_TYPE_STRUCT, "s(uqqqay)"); /* effect module info */
            if (r <= 0) {
                ADK_LOG_INFO(LOGTAG " end of effect module list r:%d", r);
                break;
            }
            sd_bus_message_read(reply, "s", &module.effect_name);
            ADK_LOG_INFO(LOGTAG " effect name: %s", module.effect_name);
            sd_bus_message_enter_container(reply, SD_BUS_TYPE_STRUCT, "uqqqay"); /* UUID */
            sd_bus_message_read(reply, "uqqq",
                &module.uuid.timeLow,
                &module.uuid.timeMid,
                &module.uuid.timeHiAndVersion,
                &module.uuid.clockSeq);
            r = sd_bus_message_read_array(reply, 'y', (const void **)&uuid_5, &length);
            if (length == 6) {
                for (int i = 0; i < length; ++i)
                {
                    module.uuid.node[i] = uuid_5[i];
                }
                snprintf(module.uuid_str, 40, "%08x-%04x-%04x-%04x-%02x%02x%02x%02x%02x%02x",
                    module.uuid.timeLow, module.uuid.timeMid, module.uuid.timeHiAndVersion, module.uuid.clockSeq,
                    uuid_5[0], uuid_5[1],
                    uuid_5[2], uuid_5[3], uuid_5[4], uuid_5[5]);
                ADK_LOG_INFO(LOGTAG " UUID: %s", module.uuid_str);
            }
            topo.effect_modules.push_back(module);
            sd_bus_message_exit_container(reply); /* UUID */
            sd_bus_message_exit_container(reply); /* effect module info */
        }
        dsp_topos_.push_back(topo);
        sd_bus_message_exit_container(reply); /* Effect module list */
        sd_bus_message_exit_container(reply); /* Topology info struct */
    }
    sd_bus_message_exit_container(reply); /* Topology list */
}

void MediaPlayerPrivate::ReadDSPTopologies() {
    int r;
    __attribute__((cleanup(sd_bus_error_free))) sd_bus_error error = SD_BUS_ERROR_NULL;
    __attribute__((cleanup(sd_bus_message_unrefp))) sd_bus_message *m = nullptr;
    __attribute__((cleanup(sd_bus_message_unrefp))) sd_bus_message *reply = nullptr;
    if (pa_d_bus) {
        r = sd_bus_message_new_method_call(pa_d_bus,
            &m,
            adk::mediaplayerlib::kQAHWServiceName,
            adk::mediaplayerlib::kQAHWObjPath,
            adk::mediaplayerlib::kDSPTopoIface,
            "GetSupportedTopologies"
            );
        if (r < 0) {
            ADK_LOG_INFO("%s, " LOGTAG " %s sd_bus_call_method failed %d", app_name_.c_str(),
                __func__, r);
        } else {

            ADK_LOG_INFO("%s, " LOGTAG "%s dbus message method success", app_name_.c_str(),
                __func__);
            r = sd_bus_call(pa_d_bus, m, -1, &error, &reply);
            if (r < 0) {
                ADK_LOG_ERROR(LOGTAG "dbus call failed %s:%s", strerror(-r), error.message);
            } else {
                ParseDbusReplyDSPTopologies(reply);
            }
        }
    }
}

void MediaPlayerPrivate::GetPPElementInfo(std::string element_name) {
    /* read PP element information */
    __attribute__((cleanup(sd_bus_message_unrefp))) sd_bus_message *m = nullptr;
    int r = sd_bus_call_method(d_bus,
        adk::mediaplayerlib::kAMServiceName,
        adk::mediaplayerlib::kAMPPConfigurationObjPath,
        adk::mediaplayerlib::kAMPPConfigurationInterface,
        "PPElement",
        NULL,
        &m,
        dbus_type_to_str<SD_BUS_TYPE_STRING>::value,
        element_name.c_str());
    if (r < 0) {
        g_print("PPElement failed : %d - %s\n", -r, strerror(-r));
    } else {
        PPElement pp_info = ProcessPPElementInfo(m);
        pp_info.name = element_name;
        DisplayPPElement(pp_info);
    }

    return;
}

PPElement MediaPlayerPrivate::ProcessPPElement(sd_bus_message *msg) {
    PPElement pa_si;

    int r = sd_bus_message_has_signature(msg, dbus_type_to_str<SD_BUS_TYPE_STRING, SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("Signature mismatch err: %d - %s", -r, strerror(-r));
        return pa_si;
    }

    pa_si.name = SdBusGetString(msg);

    r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_ARRAY,
        dbus_type_to_str<SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("parsing err: %d - %s", -r, strerror(-r));
        return pa_si;
    }

    for (;;) {
        r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_DICT_ENTRY,
            dbus_type_to_str<SD_BUS_TYPE_STRING, SD_BUS_TYPE_VARIANT>::value);

        // Parse error
        if (r < 0) {
            g_print("parsing err: %d - %s", -r, strerror(-r));
            break;
        }

        // end of array
        if (r == 0) {
            break;
        }

        std::string key = SdBusGetString(msg);
        if (key == "type") {
            pa_si.type = SdBusGetUint16FromVariant(msg);
        } else if (key == "topology_id") {
            pa_si.module_id = SdBusGetStringFromVariant(msg);
        } else {
            sd_bus_message_skip(msg, dbus_type_to_str<SD_BUS_TYPE_VARIANT>::value);
        }
        sd_bus_message_exit_container(msg);  // exit dict entry
    }
    sd_bus_message_exit_container(msg);  // exit array container
    return pa_si;
}

std::list<PPElement> MediaPlayerPrivate::ProcessPPElementList(sd_bus_message *msg) {
    std::list<PPElement> elements;

    int r = sd_bus_message_has_signature(msg, dbus_type_to_str<SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("Signature mismatch err: %d - %s", -r, strerror(-r));
        return elements;
    }

    r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_ARRAY,
        dbus_type_to_str<SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("parsing err: %d - %s", -r, strerror(-r));
        return elements;
    }

    for (;;) {
        r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_DICT_ENTRY,
            dbus_type_to_str<SD_BUS_TYPE_STRING,
                SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
                SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END>::value);

        // Parse error
        if (r < 0) {
            g_print("parsing err: %d - %s", -r, strerror(-r));
            break;
        }

        // end of array
        if (r == 0) {
            break;
        }

        PPElement pa_si = ProcessPPElement(msg);
        elements.push_back(pa_si);

        sd_bus_message_exit_container(msg);  // exit dict entry
    }
    sd_bus_message_exit_container(msg);  // exit array container
    return elements;
}

void MediaPlayerPrivate::GetPPElementsList() {
    /* read pp elements list */
    sd_bus_message *m = NULL;
    int r = sd_bus_call_method(d_bus,
        adk::mediaplayerlib::kAMServiceName,
        adk::mediaplayerlib::kAMPPConfigurationObjPath,
        adk::mediaplayerlib::kAMPPConfigurationInterface,
        "AvailablePPElements",
        NULL,
        &m,
        NULL);
    if (r < 0) {
        g_print("AvailablePPElements failed : %d - %s", -r, strerror(-r));
    } else {
        std::list<PPElement> elements = ProcessPPElementList(m);
        for (auto iter = elements.begin(); iter != elements.end(); ++iter) {
            DisplayPPElement(*iter);
        }
    }
    return;
}

std::list<PPTopology> MediaPlayerPrivate::ProcessPPTopologyList(sd_bus_message *msg) {
    std::list<PPTopology> elements;

    int r = sd_bus_message_has_signature(msg, dbus_type_to_str<SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING, SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("Signature mismatch err: %d - %s", -r, strerror(-r));
        return elements;
    }

    r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_ARRAY,
        dbus_type_to_str<SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
            SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END>::value);
    if (r < 0) {
        g_print("parsing err: %d - %s", -r, strerror(-r));
        return elements;
    }

    for (;;) {
        r = sd_bus_message_enter_container(msg, SD_BUS_TYPE_DICT_ENTRY,
            dbus_type_to_str<SD_BUS_TYPE_STRING,
                SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
                SD_BUS_TYPE_ARRAY, SD_BUS_TYPE_DICT_ENTRY_BEGIN, SD_BUS_TYPE_STRING,
                SD_BUS_TYPE_VARIANT, SD_BUS_TYPE_DICT_ENTRY_END, SD_BUS_TYPE_DICT_ENTRY_END>::value);

        // Parse error
        if (r < 0) {
            g_print("parsing err: %d - %s", -r, strerror(-r));
            break;
        }

        // end of array
        if (r == 0) {
            break;
        }

        PPTopology pa_si;
        pa_si.codec = SdBusGetString(msg);
        pa_si.elements = ProcessPPElementList(msg);
        elements.push_back(pa_si);

        sd_bus_message_exit_container(msg);  // exit dict entry
    }
    sd_bus_message_exit_container(msg);  // exit array container
    return elements;
}

#endif /* PP_CONFIG_ENABLED */

void MediaPlayerPrivate::UpdatePlaybackStatus(std::string player_name) {
    int ret;
    sd_bus_error error = SD_BUS_ERROR_NULL;
    sd_bus_message *m = NULL;
    do {
        if (d_bus) {

            if (player_name.find(app_name_) != std::string::npos) {
                //ADK_LOG_INFO("%s" LOGTAG " %s Not sending get PlaybackStatus to self",app_name_.c_str(),__func__);
                break;
            }
            //ADK_LOG_INFO("%s " LOGTAG" %s going call playback status for %s",app_name_.c_str(),__func__,player_name.c_str());
            ret = sd_bus_call_method(
                d_bus, player_name.c_str(), "/org/mpris/MediaPlayer2",
                "org.freedesktop.DBus.Properties", "Get", &error, &m, "ss",
                "org.mpris.MediaPlayer2.Player", "PlaybackStatus");
            if (ret < 0) {
                ADK_LOG_ERROR(LOGTAG "Failed to issue PlaybackStatus method call %s\n", error.message);
                break;
            }

            // Parse the response message to get the status
            std::string unique_name(sd_bus_message_get_sender(m));
            const char *playback_status;

            ret = sd_bus_message_enter_container(m, 'v', "s");
            if (ret < 0) {
                ADK_LOG_ERROR(LOGTAG "Failed to parse response message %s\n", strerror(-ret));
                break;
            }

            ret = sd_bus_message_read_basic(m, 's', &playback_status);
            if (ret < 0) {
                ADK_LOG_ERROR(LOGTAG "Failed to parse response message %s\n", strerror(-ret));
                break;
            }

            ADK_LOG_INFO(LOGTAG "player status %s\n", playback_status);

            ret = sd_bus_message_exit_container(m);
            if (ret < 0) {
                ADK_LOG_ERROR(LOGTAG "Failed to parse response message %s\n", strerror(-ret));
                break;
            }
            UpdatePlayerList(unique_name,
            player_name.substr(MPRIS_PLAYER_NAME_POS_START, player_name.length() - MPRIS_PLAYER_NAME_POS_START));

            // If the player status is playing, set the player as the current player
            if (strcmp(playback_status, "Playing") == 0) {
                active_player_ = unique_name;
            }
        }
    } while (0);

    sd_bus_error_free(&error);
    sd_bus_message_unref(m);
}

void MediaPlayerPrivate::GetActivePlayers() {
    sd_bus_error error = SD_BUS_ERROR_NULL;
    sd_bus_message *m = NULL;
    const char *contents = NULL;
    do {
        if (d_bus == NULL) {
            ADK_LOG_ERROR(LOGTAG "Failed to get user bus: \n");
            break;
        }

        std::string owner_rule = "type='signal',sender='org.freedesktop.DBus',path='/org/freedesktop/DBus',interface='org.freedesktop.DBus',member='NameOwnerChanged'";

        // Add match for the name owner change sinal on the bus name to handle event changes
        int ret = sd_bus_add_match(d_bus, NULL, owner_rule.c_str(), NameOwnerChangedCb, this);
        if (ret < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to add match for NameOwnerChanged\n");
            break;
        }

        std::string prop_rule = "type='signal',path='/org/mpris/MediaPlayer2',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'";

        // Add match for the property change sinal on the bus name to handle event changes
        ret = sd_bus_add_match(d_bus, NULL, prop_rule.c_str(), MprisPropertiesChangedCb, this);
        if (ret < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to add match for PropertiesChanged\n");
            break;
        }

        // Get already available player services on the session bus
        std::lock_guard<std::mutex> bus_lock(dbus_mutex_);
        ret = sd_bus_call_method(d_bus, "org.freedesktop.DBus",
            "/org/freedesktop/DBus", "org.freedesktop.DBus",
            "ListNames", &error, &m, NULL);
        if (ret < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to issue ListNames method call: %s\n", error.message);
            break;
        }

        ret = sd_bus_message_enter_container(m, 'a', "s");
        if (ret < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to parse response message %s\n", strerror(-ret));
            break;
        }
        for (;;) {
            ret = sd_bus_message_read_basic(m, 's', &contents);
            if (ret == 0 || ret < 0)
                break;
            // Check if the service name matches the mpris format and add to the
            // player list
            std::string name(contents), refname(MPRIS_NAME);
            if (name.compare(0, 22, refname) == 0) {
                ADK_LOG_INFO(LOGTAG "Got a MPRIS player service %s\n", contents);
                // Add the service to the player list
                UpdatePlaybackStatus(name);
            }
        }
        CurrentPlayers();

        ADK_LOG_INFO(LOGTAG " %s Active player is %s", __func__, player_list_[active_player_].c_str());

        ret = sd_bus_message_exit_container(m);
        if (ret < 0) {
            ADK_LOG_ERROR(LOGTAG "Failed to parse response message %s\n", strerror(-ret));
            break;
        }
    } while (0);
    sd_bus_error_free(&error);
    sd_bus_message_unref(m);
}


bool MediaPlayerPrivate::StopActivePlayers() {
    int ret = 0;
    ADK_LOG_INFO(LOGTAG " %s Stream type is %d",__func__, stream_type_);
    if (stream_type_ != MediaPlayer::StreamType::Music) {
        ADK_LOG_INFO(LOGTAG " Current player stream is not Music, not stopping active player");
        return true;
    }
    ADK_LOG_INFO(LOGTAG " Current active player: %s", active_player_.c_str());
    if(active_player_.length()) {
        if (player_list_[active_player_] != app_name_) {

            if (!d_bus) {
                ADK_LOG_ERROR(LOGTAG "%s no active dbus connection",__func__);
                return false;
            }
            ret = sd_bus_call_method_async(d_bus, NULL, active_player_.c_str(), "/org/mpris/MediaPlayer2",
                    "org.mpris.MediaPlayer2.Player", "Stop", MethodHandlerCb, this, nullptr);
            if (ret < 0) {
                ADK_LOG_ERROR(LOGTAG "Failed to issue method call for Stop.\n");
                return false;
            }
            std::unique_lock<std::mutex> lock(mutex_playing_);
            std::uint8_t time_sec = 10;
            std::cv_status ret;
            do{
                std::cv_status status = cond_playing_.wait_for(lock,std::chrono::seconds(time_sec));
                if (active_player_.length() == 0) {
                    //no active player
                    break;
                }
                else if (status == std::cv_status::timeout) {
                    //timed out
                    ADK_LOG_ERROR(LOGTAG "%s Timedout before stopping active player");
                    return false;
                }
                else {
                    //spurious wake up.
                    ADK_LOG_ERROR(LOGTAG " %s Unexpected wake up from cond wait. return - %u",status);
                    continue;
                }
            } while(true);
        } else {
            /*
             * I'm the active player. Invoking "Stop" instead of dbus call
             */
            Stop();
        }
    }
    return true;
}//StopActivePlayers

void MediaPlayerPrivate::DbusMPLInit() {
    ADK_LOG_INFO(LOGTAG "%s", __func__);
    int res = 0;

    std::string common_object_path = std::string(adk::mediaplayerlib::kMplDbusObjectPath);
    std::string common_interface_name = std::string(adk::mediaplayerlib::kMplDbusInterface);

    if (d_bus) {
        for (auto itr1=dbus_info_for_pp.begin(); itr1 != dbus_info_for_pp.end(); itr1++) {
            res = sd_bus_add_object_vtable(d_bus,
                NULL,
                (common_object_path + itr1->first).c_str(),  // object path
                (common_interface_name + itr1->first).c_str(),   // interface name
                std::get<0>(itr1->second),
                this);
            if(res < 0) {
                ADK_LOG_ERROR(LOGTAG "vtable creation failed for %s, %s",
                    itr1->first.c_str(), strerror(-res));
            }
        }
    } else {
        ADK_LOG_ERROR(LOGTAG "%s, No dbus connection", __func__);
    }
}

template <typename T>
void CastValueTo(void *value, Types from_type, T *to_value) {
    switch(from_type) {
        case Types::kBool: *to_value = static_cast<T>(*static_cast<bool *>(value)); break;
        case Types::kUint8: *to_value = static_cast<T>(*static_cast<uint8_t *>(value)); break;
        case Types::kUint16: *to_value = static_cast<T>(*static_cast<uint16_t *>(value)); break;
        case Types::kUint32: *to_value = static_cast<T>(*static_cast<uint32_t *>(value)); break;
        case Types::kInt32: *to_value = static_cast<T>(*static_cast<int32_t *>(value)); break;
        case Types::kUint64: *to_value = static_cast<T>(*static_cast<uint64_t *>(value)); break;
        case Types::kInt64: *to_value = static_cast<T>(*static_cast<int64_t *>(value)); break;
        case Types::kDouble: *to_value = static_cast<T>(*static_cast<double *>(value)); break;
    }
}

int MediaPlayerPrivate::pp_get_property(sd_bus *bus, const char *path,
    const char *interface, const char *property, sd_bus_message *reply, void *userdata,
    sd_bus_error *error){
    ADK_LOG_DEBUG(LOGTAG "%s, object path is : %s, interface is : %s, property is : %s",
        __func__, path, interface, property);

    int r = -1;
    MediaPlayerPrivate *mpp = static_cast<MediaPlayerPrivate *>(userdata);
    std::string pp =
        std::string(path).erase(0, std::string(adk::mediaplayerlib::kMplDbusObjectPath).length());
    std::string pp_name = std::get<1>((mpp->dbus_info_for_pp.find(pp))->second);

    GstElement *elem = mpp->IsPPElementPresent(pp_name);
    if (!elem) {
        ADK_LOG_ERROR(LOGTAG " %s, %s element is null",__func__, pp_name.c_str());
        return r;
    }

    DTable d_table = std::get<2>((mpp->dbus_info_for_pp.find(pp))->second);
    if (d_table.find(std::string(property)) == d_table.end()) {
        ADK_LOG_ERROR(LOGTAG " %s, property - %s is not present in DTable of %s",
            __func__, property, pp.c_str());
        return r;
    }

    auto val = d_table[std::string(property)];
    std::string mpl_property = std::get<0>(val);
    Types mpl_type = std::get<1>(val);

    void *mpl_value;
    bool value_boolean;
    uint8_t value_uint8;
    uint16_t value_uint16;
    uint32_t value_uint32;
    int32_t value_int32;
    uint64_t value_uint64;
    int64_t value_int64;
    double value_double;
    std::string value_string;
    switch(mpl_type) {
        case Types::kBool: mpl_value = &value_boolean; break;
        case Types::kUint8: mpl_value = &value_uint8; break;
        case Types::kUint16: mpl_value = &value_uint16; break;
        case Types::kUint32: mpl_value = &value_uint32; break;
        case Types::kInt32: mpl_value = &value_int32; break;
        case Types::kUint64: mpl_value = &value_uint64; break;
        case Types::kInt64: mpl_value = &value_int64; break;
        case Types::kDouble: mpl_value = &value_double; break;
        case Types::kStr: mpl_value = &value_string; break;
    }

    r=0;
    if (std::get<2>(val) != nullptr) {
        std::get<2>(val)(mpl_value, &r);
    } else {
        mpp->GetElemProperty(elem, mpl_property, mpl_type, mpl_value);
    }

    if(r!=0) {
        ADK_LOG_ERROR(LOGTAG " %s, failed for property - %s", __func__, property);
        return r;
    }

    const char *type = sd_bus_message_get_signature(reply, 0);
    switch(*type) {
        case SD_BUS_TYPE_BYTE: {
            if (mpl_type != Types::kUint8) {
                CastValueTo(mpl_value, mpl_type, &value_uint8);
            }
            r = sd_bus_message_append(reply, type, value_uint8);
        } break;
        case SD_BUS_TYPE_INT32: {
            if (mpl_type != Types::kInt32) {
                CastValueTo(mpl_value, mpl_type, &value_int32);
            }
            r = sd_bus_message_append(reply, type, value_int32);
        } break;
        case SD_BUS_TYPE_UINT32: {
            if (mpl_type != Types::kUint32) {
                CastValueTo(mpl_value, mpl_type, &value_uint32);
            }
            r = sd_bus_message_append(reply, type, value_uint32);
        } break;
        case SD_BUS_TYPE_UINT64: {
            if (mpl_type != Types::kUint64) {
                CastValueTo(mpl_value, mpl_type, &value_uint64);
            }
            r = sd_bus_message_append(reply, type, value_uint64);
        } break;
        case SD_BUS_TYPE_DOUBLE: {
            if (mpl_type != Types::kDouble) {
                CastValueTo(mpl_value, mpl_type, &value_double);
            }
            r = sd_bus_message_append(reply, type, value_double);
        } break;
        case SD_BUS_TYPE_BOOLEAN: {
            if (mpl_type != Types::kInt32) {
                CastValueTo(mpl_value, mpl_type, &value_int32);
            }
            r = sd_bus_message_append(reply, type, value_int32);
        } break;
        case SD_BUS_TYPE_STRING: {
            r = sd_bus_message_append(reply, type, value_string.c_str());
        } break;
        default:
            ADK_LOG_ERROR(LOGTAG "%s, signature of type : %s is not yet handled\n", __func__, type);
            break;
    }

    if (r < 0)
        ADK_LOG_ERROR(LOGTAG "%s, failed", __func__);
    return r;
}

}  // namespace adk
