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

#ifndef _MEDIAPLAYERLIB__H
#define _MEDIAPLAYERLIB__H

#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace adk {
typedef struct MediaPlayerPrivate MediaPlayerPrivate;

class MediaPlayer {
 public:
    enum Result {
        Success,
        Failure,
        Async
    };

    enum StreamType {
        Music,
        Cue,
        Tone,
        Alarm,
        VoiceUI,
        Call
    };

    enum class State {
        Playing,
        Paused,
        Stopped
    };

    enum ErrorType { GENERAL };

    static std::unique_ptr<MediaPlayer> Create(std::string app_name, StreamType type = Music);

    struct MediaInfo {
        std::string format;
    };

    ~MediaPlayer();

    bool SetSource(std::string uri);
    bool SetSource(MediaInfo info, std::function<void(size_t size)> needDataCb);

    bool Next();
    bool Previous();
    Result Play();
    Result Pause();
    Result Stop();

    bool PushBuffer(void *data, size_t size);
    bool PushEndOfStream();
    size_t GetBufferLevel();

    std::chrono::nanoseconds GetDuration();
    std::chrono::nanoseconds GetPosition();
    Result Seek(std::chrono::nanoseconds position);

    State GetState();

    void SetOnErrorCb(std::function<void(ErrorType error_type, std::string error_msg, std::string debug_msg)> onErrorCb);
    void SetOnEndOfStreamCb(std::function<void(void)> onEndOfStreamCb);
    void SetOnAsyncDoneCb(std::function<void(void)> onAsyncDoneCb);
    void SetOnStateChangedCb(std::function<void(State new_state)> onStateChangedCb);
    void SetNextCb(std::function<void(void)> onNextCb);
    void SetPreviousCb(std::function<void(void)> onPreviousCb);

 private:
    MediaPlayer();

    std::shared_ptr<MediaPlayerPrivate> priv_;
    bool isSetSourceBufferFeedDone_;
};
}  // namespace adk

#endif
