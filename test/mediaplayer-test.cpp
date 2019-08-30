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

#include <atomic>
#include <cmath>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <thread>

#include <glib.h>

#include <adk/mediaplayer.h>
#include <systemd/sd-bus.h>
#include <vector>
#include "gtest/gtest.h"

#define LOCAL_MEDIA_FILE_SHORT "file:///usr/share/sounds/alsa/Front_Center.wav"
#define LOCAL_MEDIA_FILE_LONG "file://" DATA_PATH "/audio.ogg"
#define BAD_LOCAL_MEDIA_FILE "file:///dev/zero"
#define COVER_ART DATA_PATH "/image.png"
#define LOCAL_MEDIA_MP4_FILE DATA_PATH "/audio.m4a"

#define SIZE 88200

using namespace std::placeholders;

class MediaPlayerTest : public ::testing::Test {
 public:
    bool WaitForObserver() {
        cond.wait(lock);

        return true;
    }

    void OnError(adk::MediaPlayer::ErrorType error_type G_GNUC_UNUSED,
        std::string error_msg G_GNUC_UNUSED, std::string debug_msg G_GNUC_UNUSED) {
        onErrorCalled = true;
        cond.notify_one();
    }

    void OnAsyncDone(void) {
        onAsyncDoneCalled = true;
        cond.notify_one();
    }

    void OnEndOfStream(void) {
        onEndOfStreamCalled = true;
        cond.notify_one();
    }

    void OnStateChanged(adk::MediaPlayer::State new_state) {
        onStateChangedCalled = true;
        current_state = new_state;

        cond.notify_one();
    }

    void OnMetadataChanged(void) {
        onMetadataChangedCalled = true;
    }

    void OnLoopModeChanged(adk::MediaPlayer::LoopMode mode G_GNUC_UNUSED) {
        OnLoopModeChangedCalled = true;
    }

    void OnShuffleStatusChanged(bool status G_GNUC_UNUSED) {
        OnShuffleStatusChangedCalled = true;
    }

    bool onErrorCalled = false, onAsyncDoneCalled = false, OnShuffleStatusChangedCalled = true, OnLoopModeChangedCalled = true, onEndOfStreamCalled = false, onStateChangedCalled = false, onMetadataChangedCalled = false;
    adk::MediaPlayer::State current_state;

 protected:
    virtual void SetUp() {
        lock = std::unique_lock<std::mutex>(mutex);
    }

    virtual void TearDown() {
    }

 private:
    std::mutex mutex;
    std::unique_lock<std::mutex> lock;
    std::condition_variable cond;
};

TEST_F(MediaPlayerTest, CreationTest) {
    auto player = adk::MediaPlayer::Create("test-app-create");

    ASSERT_NE(nullptr, player);
}

TEST_F(MediaPlayerTest, SetSource) {
    auto player = adk::MediaPlayer::Create("test-app-set-uri");

    // Valid URI
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));

    EXPECT_TRUE(player->SetSource(BAD_LOCAL_MEDIA_FILE));

    // Invalid URI
    EXPECT_FALSE(player->SetSource(""));
}

TEST_F(MediaPlayerTest, Play) {
    auto player = adk::MediaPlayer::Create("test-app-play");
    auto res = adk::MediaPlayer::Failure;

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // No URI is set
    EXPECT_EQ(adk::MediaPlayer::Failure, player->Play());

    // Local file is set as URI
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    // While playback
    res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);

    // Bad file as URI
    EXPECT_TRUE(player->SetSource(BAD_LOCAL_MEDIA_FILE));
    res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Failure || res == adk::MediaPlayer::Async);
    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onErrorCalled);
    onErrorCalled = false;
}

TEST_F(MediaPlayerTest, Pause) {
    auto player = adk::MediaPlayer::Create("test-app-pause");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // No URI is set
    EXPECT_EQ(adk::MediaPlayer::Failure, player->Pause());

    // While Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    player->Play();
    auto res = player->Pause();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
}

TEST_F(MediaPlayerTest, Stop) {
    auto player = adk::MediaPlayer::Create("test-app-stop");

    // No URI is set
    EXPECT_EQ(adk::MediaPlayer::Success, player->Stop());

    // While Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    player->Play();
    EXPECT_EQ(adk::MediaPlayer::Success, player->Stop());
}

TEST_F(MediaPlayerTest, MultiSetSource) {
    auto player = adk::MediaPlayer::Create("test-app-multi-setsource");

    std::cout << " SetSourcePlay " << std::endl;
    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    player->Play();
    auto res = player->Pause();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
    player->Stop();

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
}

TEST_F(MediaPlayerTest, Loop) {
    auto player = adk::MediaPlayer::Create("test-app-loop");

    auto onLoopModeChanged = std::bind(std::mem_fn(&MediaPlayerTest::OnLoopModeChanged), this, _1);
    player->SetLoopModeChangeCb(onLoopModeChanged);

    EXPECT_EQ(adk::MediaPlayer::LoopMode::None, player->GetLoopMode());

    player->SetLoopMode(adk::MediaPlayer::LoopMode::Track);
    EXPECT_TRUE(OnLoopModeChangedCalled);
    EXPECT_EQ(adk::MediaPlayer::LoopMode::Track, player->GetLoopMode());
    OnLoopModeChangedCalled = false;
}

TEST_F(MediaPlayerTest, Shuffle) {
    auto player = adk::MediaPlayer::Create("test-app-shuffle");

    auto onShuffleStatusChanged = std::bind(std::mem_fn(&MediaPlayerTest::OnShuffleStatusChanged), this, _1);
    player->SetShuffleStatusChangeCb(onShuffleStatusChanged);

    EXPECT_FALSE(player->GetShuffleStatus());

    player->SetShuffleStatus(true);
    EXPECT_TRUE(OnShuffleStatusChangedCalled);
    EXPECT_TRUE(player->GetShuffleStatus());
    OnShuffleStatusChangedCalled = false;
}

TEST_F(MediaPlayerTest, GetDuration) {
    auto player = adk::MediaPlayer::Create("test-app-get-duration");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // No URI is set
    EXPECT_EQ(0, (player->GetDuration()).count());

    // No Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    EXPECT_EQ(0, (player->GetDuration()).count());

    // While Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
    ASSERT_NE(0, (player->GetDuration()).count());
}

TEST_F(MediaPlayerTest, GetPosition) {
    auto player = adk::MediaPlayer::Create("test-app-get-position");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // No URI is set
    EXPECT_EQ(0, (player->GetPosition()).count());

    // No Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    EXPECT_EQ(0, (player->GetPosition()).count());

    // While Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    std::this_thread::sleep_for(std::chrono::seconds(1));
    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 0.5 && position.count() < 1.5);
}

TEST_F(MediaPlayerTest, Seek) {
    auto player = adk::MediaPlayer::Create("test-app-seek");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // Beyond Duration
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_SHORT));
    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
    EXPECT_TRUE(player->Seek(std::chrono::seconds(3)) == adk::MediaPlayer::Failure);

    // While Playback
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
    EXPECT_TRUE(player->Seek(std::chrono::seconds(100)) == adk::MediaPlayer::Success);
    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;
    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 99 && position.count() < 101);
}

TEST_F(MediaPlayerTest, SeekUriWithOffset) {
    auto player = adk::MediaPlayer::Create("test-app-seek-uri-with-offset");

    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    player->SetOnAsyncDoneCb(onAsyncDone);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    EXPECT_TRUE(player->Seek(std::chrono::seconds(10)) == adk::MediaPlayer::Success);

    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 9 && position.count() < 11);
}

TEST_F(MediaPlayerTest, GetState) {
    auto player = adk::MediaPlayer::Create("test-app-state");

    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // No URI is set
    EXPECT_EQ(adk::MediaPlayer::State::Stopped, player->GetState());

    // While Playback with Blocking GetState() method.
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    auto res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
    EXPECT_EQ(adk::MediaPlayer::State::Playing, player->GetState());

    res = player->Pause();
    EXPECT_TRUE(res == adk::MediaPlayer::Success || res == adk::MediaPlayer::Async);
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }
    EXPECT_EQ(adk::MediaPlayer::State::Paused, player->GetState());

    res = player->Stop();
    EXPECT_EQ(adk::MediaPlayer::Success, res);
    EXPECT_EQ(adk::MediaPlayer::State::Stopped, player->GetState());
}

TEST_F(MediaPlayerTest, GetCurrentState) {
    auto player = adk::MediaPlayer::Create("get-current-state");

    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    player->SetOnAsyncDoneCb(onAsyncDone);

    // While Playback.
    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    player->Play();

    // Non Blocking GetCurrentState() method.
    auto ret = player->GetCurrentState();

    /** Initially player will be in Stopped State Wait Untill Result
     * become success. */
    while (std::get<1>(ret) != adk::MediaPlayer::Result::Success) {
        ret = player->GetCurrentState();
    }

    EXPECT_EQ(adk::MediaPlayer::State::Playing, std::get<0>(ret));
    EXPECT_EQ(adk::MediaPlayer::Result::Success, std::get<1>(ret));
}

TEST_F(MediaPlayerTest, PlayBuffer) {
    auto player = adk::MediaPlayer::Create("test-app-play-buffer");

    auto endOfStream = std::bind(std::mem_fn(&MediaPlayerTest::OnEndOfStream), this);
    player->SetOnEndOfStreamCb(endOfStream);

    int16_t buffer[SIZE];
    int i;
    int16_t amp = 0.5 * 32767;

    for (i = 0; i < SIZE; i++) {
        buffer[i] = (int16_t)(amp * sin((440.0 * (2 * 3.1415926536) * (double)i) / 44100.0));
    }

    adk::MediaPlayer::MediaInfo info = {
        .format =
            "audio/x-raw, channels=(int)1, rate=(int)44100, "
            "format=(string)S16LE, layout=(string)interleaved"};

    // Run the test 3 times
    auto rep = 3;
    while (rep--) {
        auto index = 0;
        auto end = false;

        auto res = player->SetSource(info, [&](size_t size) {
            int samples = size / 2;

            // We expect to not get the need data callback once we hit end-of-stream
            EXPECT_FALSE(end);

            if (index < SIZE) {
                samples = MIN(samples, SIZE - index);
                EXPECT_TRUE(player->PushBuffer(buffer + index, samples * 2));
                index += samples;
            } else {
                end = true;
                EXPECT_TRUE(player->PushEndOfStream());
            } },
            NULL);

        EXPECT_TRUE(res);

        res = player->Play();

        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onEndOfStreamCalled);
        onEndOfStreamCalled = false;
    }
}

TEST_F(MediaPlayerTest, PlayBufferWithTimeStamp) {
    auto player = adk::MediaPlayer::Create("test-app-play-buffer-with-timestamp", adk::MediaPlayer::StreamType::Music, adk::MediaPlayer::Flags::Timestamp);

    auto endOfStream = std::bind(std::mem_fn(&MediaPlayerTest::OnEndOfStream), this);
    player->SetOnEndOfStreamCb(endOfStream);

    int16_t buffer[SIZE];
    int i;
    int16_t amp = 0.5 * 32767;
    auto index = 0;
    std::chrono::nanoseconds ts;
    std::chrono::nanoseconds duration;
    double datarate = 44100 * 1 * 2;

    for (i = 0; i < SIZE; i++) {
        buffer[i] = (int16_t)(amp * sin((440.0 * (2 * 3.1415926536) * (double)i) / 44100.0));
    }

    adk::MediaPlayer::MediaInfo info = {
        .format =
            "audio/x-raw, channels=(int)1, rate=(int)44100, "
            "format=(string)S16LE, layout=(string)interleaved"};

    auto res = player->SetSource(info, [&](size_t size) {
        int samples = size / 2;
        if (index < SIZE) {
            samples = MIN(samples, SIZE - index);
            uint64_t dur = (uint64_t)(((double)(samples)/datarate)*1000*1000*1000);
            duration = std::chrono::nanoseconds(dur);

            EXPECT_TRUE(player->PushBuffer(buffer + index, samples * 2, duration, ts));
            ts += std::chrono::nanoseconds(dur);
            index += samples;
        } else {
            EXPECT_TRUE(player->PushEndOfStream());
        } },
        NULL);

    EXPECT_TRUE(res);

    res = player->Play();

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onEndOfStreamCalled);
    onEndOfStreamCalled = false;
}

TEST_F(MediaPlayerTest, BufferLevel) {
    auto player = adk::MediaPlayer::Create("test-app-buffer-level");

    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    player->SetOnAsyncDoneCb(onAsyncDone);

    int16_t buffer[SIZE];
    long index;
    int i;
    int16_t amp = 0.5 * 32767;

    for (i = 0; i < SIZE; i++) {
        buffer[i] = (int16_t)(amp * sin((440.0 * (2 * 3.1415926536) * (double)i) / 44100.0));
    }

    adk::MediaPlayer::MediaInfo info = {
        .format =
            "audio/x-raw, channels=(int)1, rate=(int)44100, "
            "format=(string)S16LE, layout=(string)interleaved"};

    auto res = player->SetSource(info, [&](size_t size) {
        int samples = size / 2;

        if (index < SIZE) {
            samples = MIN(samples, SIZE - index);
            player->PushBuffer(buffer + index, samples * 2);
            index += samples;
        } else {
            player->PushEndOfStream();
        } },
        NULL);

    EXPECT_TRUE(res);

    res = player->Pause();

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    player->PushBuffer(buffer, 10000);
    EXPECT_EQ(player->GetBufferLevel(), 10000);
}

TEST_F(MediaPlayerTest, ReadFileSeek) {
    auto player = adk::MediaPlayer::Create("test-app-read-file-seek");

    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    player->SetOnAsyncDoneCb(onAsyncDone);

    auto endOfStream = std::bind(std::mem_fn(&MediaPlayerTest::OnEndOfStream), this);
    player->SetOnEndOfStreamCb(endOfStream);

    std::ifstream file(LOCAL_MEDIA_MP4_FILE, std::ifstream::in);
    file.seekg(0, file.end);
    auto file_size = file.tellg();
    file.seekg(0);

    EXPECT_TRUE(file.good());

    auto res = player->SetSource(
        [&](size_t size) {
            char buf[size];
            auto pos = file.tellg();

            file.read(buf, size);

            size = pos + (int64_t)size > file_size ? file_size - pos : size;
            EXPECT_TRUE(player->PushBuffer(buf, size));

            if (file.eof())
                file.clear();
        },
        [&](uint64_t offset) {
            file.seekg(offset);
        });

    EXPECT_TRUE(player->Seek(std::chrono::seconds(10)) == adk::MediaPlayer::Success);

    EXPECT_TRUE(res);

    res = player->Play();
    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 9 && position.count() < 11);

    std::this_thread::sleep_for(std::chrono::seconds(1));
    EXPECT_TRUE(player->Seek(std::chrono::seconds(20)) == adk::MediaPlayer::Success);

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    position = player->GetPosition();
    EXPECT_TRUE(position.count() > 19 && position.count() < 21);

    EXPECT_TRUE(player->Seek(std::chrono::seconds(138)) == adk::MediaPlayer::Success);

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onEndOfStreamCalled);
    onEndOfStreamCalled = false;

    file.close();
}

TEST_F(MediaPlayerTest, PlayBufferSeek) {
    auto player = adk::MediaPlayer::Create("test-app-play-buffer-seek");

    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    player->SetOnAsyncDoneCb(onAsyncDone);

    int16_t buffer[SIZE * 8];
    int i;
    int16_t amp = 0.5 * 32767;

    for (i = 0; i < (SIZE * 8); i++) {
        buffer[i] = (int16_t)(amp * sin((440.0 * (2 * 3.1415926536) * (double)i) / 44100.0));
    }

    adk::MediaPlayer::MediaInfo info = {
        .format =
            "audio/x-raw, channels=(int)1, rate=(int)44100, "
            "format=(string)S16LE, layout=(string)interleaved"};

    auto index = 0;

    auto res = player->SetSource(info,
        [&](size_t size) {
            int samples = size / 2;

            if (index < SIZE) {
                samples = MIN(samples, SIZE - index);
                EXPECT_TRUE(player->PushBuffer(buffer + index, samples * 2));
                index += samples;
            } else {
                EXPECT_TRUE(player->PushEndOfStream());
            }
        },
        [&](uint16_t offset) {
            /* convert offset to bytes */
            index = (offset * 1 * 44100) / 1000000000;
        });

    EXPECT_TRUE(res);

    res = player->Play();
    std::this_thread::sleep_for(std::chrono::seconds(1));

    EXPECT_TRUE(player->Seek(std::chrono::seconds(2)) == adk::MediaPlayer::Success);

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 1 && position.count() < 3);
}

TEST_F(MediaPlayerTest, PlayBufferEnoughData) {
    auto player = adk::MediaPlayer::Create("test-app-play-buffer-enough-data");

    auto endOfStream = std::bind(std::mem_fn(&MediaPlayerTest::OnEndOfStream), this);
    player->SetOnEndOfStreamCb(endOfStream);

    auto BUF_SIZE = SIZE * 10;
    int16_t buffer[BUF_SIZE];
    int i;
    int16_t amp = 0.5 * 32767;

    std::condition_variable need_data_cond;
    std::mutex need_data_mutex;
    std::unique_lock<std::mutex> need_data_lock;

    need_data_lock = std::unique_lock<std::mutex>(need_data_mutex);

    for (i = 0; i < BUF_SIZE; i++) {
        buffer[i] = (int16_t)(amp * sin((440.0 * (2 * 3.1415926536) * (double)i) / 44100.0));
    }

    adk::MediaPlayer::MediaInfo info = {
        .format =
            "audio/x-raw, channels=(int)1, rate=(int)44100, "
            "format=(string)S16LE, layout=(string)interleaved"};

    auto index = 0;
    auto buf_size = 0;
    std::atomic<bool> enough_data(false);

    auto res = player->SetSource(info, [&](size_t size G_GNUC_UNUSED) {
        if(enough_data.load()) {
            enough_data = false;
            need_data_cond.notify_one();
        } },
        NULL,
        [&]() {
            enough_data = true;
        });

    EXPECT_TRUE(res);

    res = player->Play();

    while (1) {
        if (enough_data.load()) {
            /* Pushing Buffer before wait to appsrc which has enough data will result
             * in another enough data so pushing it after wait of next need data */
            need_data_cond.wait(need_data_lock);
            buf_size = 2000;
        } else {
            buf_size = 20000;
        }

        if (index < BUF_SIZE) {
            /* pushing buf_size or lesser samples */
            auto samples = MIN(buf_size, BUF_SIZE - index);
            EXPECT_TRUE(player->PushBuffer(buffer + index, samples));
            index += samples;
        } else {
            EXPECT_TRUE(player->PushEndOfStream());
            break;
        }
    }

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onEndOfStreamCalled);
    onEndOfStreamCalled = false;
}

TEST_F(MediaPlayerTest, GetMetadata) {
    auto player = adk::MediaPlayer::Create("test-app-get-metadata");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    auto onMetadataChanged = std::bind(std::mem_fn(&MediaPlayerTest::OnMetadataChanged), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);
    player->SetOnMetadataChangedCb(onMetadataChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    EXPECT_TRUE(onMetadataChangedCalled);
    onMetadataChangedCalled = false;

    std::map<adk::MediaPlayer::Tag, std::string> metadata = player->GetMetadata();

    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Album], "Dummy-Album");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Artist], "Dummy-Artist");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::AudioBitrate], "80000");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Duration], "139319727891");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Genre], "Rock,Jazz");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Title], "Dummy-Title");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Channels], "1");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::SampleFormat], "F32LE");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::SampleRate], "44100");

    int16_t buffer[SIZE];
    int i;
    int16_t amp = 0.5 * 32767;

    for (i = 0; i < SIZE; i++) {
        buffer[i] = (int16_t)(amp * sin((440.0 * (2 * 3.1415926536) * (double)i) / 44100.0));
    }

    adk::MediaPlayer::MediaInfo info = {
        .format =
            "audio/x-raw, channels=(int)1, rate=(int)44100, "
            "format=(string)S16LE, layout=(string)interleaved"};

    auto index = 0;
    auto end = false;

    auto ret = player->SetSource(info, [&](size_t size) {
            int samples = size / 2;

            // We expect to not get the need data callback once we hit end-of-stream
            EXPECT_FALSE(end);

            if (index < SIZE) {
                samples = MIN(samples, SIZE - index);
                EXPECT_TRUE(player->PushBuffer(buffer + index, samples * 2));
                index += samples;
            } else {
                end = true;
                EXPECT_TRUE(player->PushEndOfStream());
            } },
        NULL);

    EXPECT_TRUE(ret);

    res = player->Play();

    EXPECT_TRUE(WaitForObserver());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    metadata = player->GetMetadata();

    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Channels], "1");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::SampleFormat], "S16LE");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::SampleRate], "44100");
}

TEST_F(MediaPlayerTest, CoverArt) {
    auto player = adk::MediaPlayer::Create("test-app-album-art");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    auto onMetadataChanged = std::bind(std::mem_fn(&MediaPlayerTest::OnMetadataChanged), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);
    player->SetOnMetadataChangedCb(onMetadataChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    EXPECT_TRUE(onMetadataChangedCalled);
    onMetadataChangedCalled = false;

    std::map<adk::MediaPlayer::Tag, std::string> metadata = player->GetMetadata();

    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::CoverArt], "/tmp/cover_art_test-app-album-art.png");

    std::ifstream file1("/tmp/cover_art_test-app-album-art.png", std::ifstream::in);
    std::ifstream file2(COVER_ART, std::ifstream::in);

    file1.seekg(0, file1.end);
    long size1 = file1.tellg();
    file1.seekg(0);

    file2.seekg(0, file2.end);
    long size2 = file2.tellg();
    file2.seekg(0);

    EXPECT_EQ(size1, size2);

    char *buffer1 = new char[size1];
    char *buffer2 = new char[size2];

    file1.read(buffer1, size1);
    file2.read(buffer2, size2);

    EXPECT_EQ(memcmp(buffer1, buffer2, size1), 0);

    // release dynamically-allocated memory
    delete[] buffer1;
    delete[] buffer2;

    file1.close();
    file2.close();

    std::map<adk::MediaPlayer::Tag, std::string> m;

    m[adk::MediaPlayer::Tag::CoverArt] = COVER_ART;

    player->SetMetadata(m);

    EXPECT_TRUE(onMetadataChangedCalled);
    onMetadataChangedCalled = false;

    metadata = player->GetMetadata();

    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::CoverArt], COVER_ART);
}

TEST_F(MediaPlayerTest, SetMetadata) {
    auto player = adk::MediaPlayer::Create("test-app-set-metadata");

    auto onError = std::bind(std::mem_fn(&MediaPlayerTest::OnError), this, _1, _2, _3);
    auto onAsyncDone = std::bind(std::mem_fn(&MediaPlayerTest::OnAsyncDone), this);
    auto onMetadataChanged = std::bind(std::mem_fn(&MediaPlayerTest::OnMetadataChanged), this);

    player->SetOnErrorCb(onError);
    player->SetOnAsyncDoneCb(onAsyncDone);
    player->SetOnMetadataChangedCb(onMetadataChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    auto res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    std::map<adk::MediaPlayer::Tag, std::string> m;

    m[adk::MediaPlayer::Tag::Album] = "This Isn't Magic";
    m[adk::MediaPlayer::Tag::Artist] = "Murphy";
    m[adk::MediaPlayer::Tag::Genre] = "Jazz";

    player->SetMetadata(m);

    EXPECT_TRUE(onMetadataChangedCalled);
    onMetadataChangedCalled = false;

    std::map<adk::MediaPlayer::Tag, std::string> metadata = player->GetMetadata();

    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Album], "This Isn't Magic");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Artist], "Murphy");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Genre], "Jazz");

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));
    res = player->Play();
    if (res == adk::MediaPlayer::Async) {
        EXPECT_TRUE(WaitForObserver());
        EXPECT_TRUE(onAsyncDoneCalled);
        onAsyncDoneCalled = false;
    }

    EXPECT_TRUE(onMetadataChangedCalled);
    onMetadataChangedCalled = false;

    metadata = player->GetMetadata();

    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Album], "Dummy-Album");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Artist], "Dummy-Artist");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::AudioBitrate], "80000");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Duration], "139319727891");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Genre], "Rock,Jazz");
    EXPECT_EQ(metadata[adk::MediaPlayer::Tag::Title], "Dummy-Title");
}

class MPRISTest : public ::testing::Test {
 public:
    bool WaitForObserverSc() {
        cond_sc.wait(lock_sc);

        return true;
    }

    bool WaitForObserverAsync() {
        cond_async.wait(lock_async);

        return true;
    }

    void OnStateChanged(adk::MediaPlayer::State new_state) {
        onStateChangedCalled = true;
        current_state = new_state;

        cond_sc.notify_one();
    }

    void OnAsyncDone(void) {
        onAsyncDoneCalled = true;

        cond_async.notify_one();
    }

    void OnNext(void) {
        onNextCalled = true;
    }

    void OnPrevious(void) {
        onPreviousCalled = true;
    }

    void OnLoopModeChanged(adk::MediaPlayer::LoopMode mode G_GNUC_UNUSED) {
        OnLoopModeChangedCalled = true;
    }

    void OnShuffleStatusChanged(bool status G_GNUC_UNUSED) {
        OnShuffleStatusChangedCalled = true;
    }

    void OnPlay(void) {
        onPlayCalled = true;
    }

    void OnPause(void) {
        onPauseCalled = true;
    }

    void OnStop(void) {
        onStopCalled = true;
    }

    static int properties_changed_cb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED) {
        MPRISTest *mpris_test = (MPRISTest *)userdata;

        mpris_test->onPropertiesChanged = true;

        return 1;
    }

    bool onStateChangedCalled = false, OnLoopModeChangedCalled = false, OnShuffleStatusChangedCalled = false, onPropertiesChanged = false,
         onNextCalled = false, onPreviousCalled = false, onAsyncDoneCalled = false, onPlayCalled = false, onPauseCalled = false, onStopCalled = false;
    adk::MediaPlayer::State current_state;
    sd_bus_message *m = NULL;
    sd_bus *bus;
    const char *read_msg;

 protected:
    virtual void SetUp() {
        lock_sc = std::unique_lock<std::mutex>(mutex_sc);
        lock_async = std::unique_lock<std::mutex>(mutex_async);

        int r = sd_bus_open_user(&bus);
        if (r < 0) {
            return;
        }
    }

    virtual void TearDown() {
        sd_bus_flush_close_unref(bus);
    }

 private:
    std::mutex mutex_sc, mutex_async;
    std::unique_lock<std::mutex> lock_sc, lock_async;
    std::condition_variable cond_sc, cond_async;
};

TEST_F(MPRISTest, CreationTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-creation-test");

    /* Issue the method call and store the respons message in m */
    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-creation-test", /* service to contact */
        "/org/mpris/MediaPlayer2",                    /* object path */
        "org.freedesktop.DBus.Introspectable",        /* interface name */
        "Introspect",                                 /* method name */
        NULL,                                         /* object to return error in */
        &m,                                           /* return message on success */
        NULL);                                        /* input signature */

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);
}

TEST_F(MPRISTest, NextPreviousTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-next-previous-test");

    auto onNext = std::bind(std::mem_fn(&MPRISTest::OnNext), this);
    auto onPrevious = std::bind(std::mem_fn(&MPRISTest::OnPrevious), this);

    player->SetNextCb(onNext);
    player->SetPreviousCb(onPrevious);

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-next-previous-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Next",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    EXPECT_TRUE(onNextCalled);
    onNextCalled = false;

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-next-previous-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Previous",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    EXPECT_TRUE(onPreviousCalled);
    onPreviousCalled = false;
}

TEST_F(MPRISTest, LoopTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-loop-test");

    auto onLoopModeChanged = std::bind(std::mem_fn(&MPRISTest::OnLoopModeChanged), this, _1);
    player->SetLoopModeChangeCb(onLoopModeChanged);

    std::string rule;
    rule = "type='signal',";
    rule += "sender='org.mpris.MediaPlayer2.MPRIS-loop-test',";
    rule += "interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'";

    int ret = sd_bus_add_match(bus, NULL, rule.c_str(), properties_changed_cb, this);
    EXPECT_GT(ret, 0);

    player->SetLoopMode(adk::MediaPlayer::LoopMode::Track);
    int r;

    for (;;) {
        r = sd_bus_process(bus, NULL);
        if ((r < 0) || (r > 0 && onPropertiesChanged == true))
            break;

        if (r > 0)
            continue;

        r = sd_bus_wait(bus, (uint64_t)-1);
        if (r < 0)
            break;
    }

    EXPECT_TRUE(onPropertiesChanged);
    onPropertiesChanged = false;

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-loop-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "LoopStatus");

    EXPECT_GT(r, 0);

    const char *loop_mode;

    r = sd_bus_message_enter_container(m, 'v', "s");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 's', &loop_mode);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(strcmp(loop_mode, "Track"), 0);
}

TEST_F(MPRISTest, ShuffleTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-shuffle-test");

    auto onShuffleStatusChanged = std::bind(std::mem_fn(&MPRISTest::OnShuffleStatusChanged), this, _1);
    player->SetShuffleStatusChangeCb(onShuffleStatusChanged);

    std::string rule;
    rule = "type='signal',";
    rule += "sender='org.mpris.MediaPlayer2.MPRIS-shuffle-test',";
    rule += "interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'";

    int ret = sd_bus_add_match(bus, NULL, rule.c_str(), properties_changed_cb, this);
    EXPECT_GT(ret, 0);

    player->SetShuffleStatus(true);
    int r;

    for (;;) {
        r = sd_bus_process(bus, NULL);
        if ((r < 0) || (r > 0 && onPropertiesChanged == true))
            break;

        if (r > 0)
            continue;

        r = sd_bus_wait(bus, (uint64_t)-1);
        if (r < 0)
            break;
    }

    EXPECT_TRUE(onPropertiesChanged);
    onPropertiesChanged = false;

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-shuffle-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "Shuffle");

    EXPECT_GT(r, 0);

    bool shuffle_status;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &shuffle_status);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_TRUE(shuffle_status);
}

TEST_F(MPRISTest, PlayTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-play-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    auto onPlay = std::bind(std::mem_fn(&MPRISTest::OnPlay), this);
    player->SetOnStateChangedCb(onStateChanged);
    player->SetPlayCb(onPlay);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-play-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Play",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    sd_bus_message_unref(m);
}

TEST_F(MPRISTest, PlayPauseStopCbTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-play-pause-stop-cb-test");

    auto onPlay = std::bind(std::mem_fn(&MPRISTest::OnPlay), this);
    auto onPause = std::bind(std::mem_fn(&MPRISTest::OnPause), this);
    auto onStop = std::bind(std::mem_fn(&MPRISTest::OnStop), this);
    player->SetPlayCb(onPlay);
    player->SetPauseCb(onPause);
    player->SetStopCb(onStop);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    // For Play() MPRIS method
    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-play-pause-stop-cb-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Play",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    EXPECT_TRUE(onPlayCalled);
    onPlayCalled = false;

    // For Pause() MPRIS method
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-play-pause-stop-cb-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Pause",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    EXPECT_TRUE(onPauseCalled);
    onPauseCalled = false;

    // For PlayPause() MPRIS method
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-play-pause-stop-cb-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "PlayPause",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    EXPECT_TRUE(onPlayCalled);
    onPlayCalled = false;

    // For Stop() MPRIS method
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-play-pause-stop-cb-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Stop",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    EXPECT_TRUE(onStopCalled);
    onStopCalled = false;

    sd_bus_message_unref(m);
}

TEST_F(MPRISTest, PauseTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-pause-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-pause-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Pause",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    if (current_state != adk::MediaPlayer::State::Paused) {
        EXPECT_TRUE(WaitForObserverSc());
        EXPECT_TRUE(onStateChangedCalled);
        onStateChangedCalled = false;
    }

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Paused);
}

TEST_F(MPRISTest, PlayPauseTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-playpause-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-playpause-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "PlayPause",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    if (current_state != adk::MediaPlayer::State::Paused) {
        EXPECT_TRUE(WaitForObserverSc());
        EXPECT_TRUE(onStateChangedCalled);
        onStateChangedCalled = false;
    }

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Paused);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-playpause-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "PlayPause",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    if (current_state != adk::MediaPlayer::State::Playing) {
        EXPECT_TRUE(WaitForObserverSc());
        EXPECT_TRUE(onStateChangedCalled);
        onStateChangedCalled = false;
    }

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);
}

TEST_F(MPRISTest, StopTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-test-stop");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-test-stop",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Stop",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    if (current_state != adk::MediaPlayer::State::Stopped) {
        EXPECT_TRUE(WaitForObserverSc());
        EXPECT_TRUE(onStateChangedCalled);
        onStateChangedCalled = false;
    }

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Stopped);
}

TEST_F(MPRISTest, OpenUriTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-openuri-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-openuri-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "OpenUri",
        NULL,
        &m,
        "s",
        LOCAL_MEDIA_FILE_LONG);

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    // OpenUri also triggers playback
    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);
}

TEST_F(MPRISTest, SeekTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-seek-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    auto onAsyncDone = std::bind(std::mem_fn(&MPRISTest::OnAsyncDone), this);
    auto onNext = std::bind(std::mem_fn(&MPRISTest::OnNext), this);

    player->SetNextCb(onNext);
    player->SetOnAsyncDoneCb(onAsyncDone);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    std::this_thread::sleep_for(std::chrono::seconds(2));

    // when seeked time is within duration
    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-seek-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Seek",
        NULL,
        &m,
        "x",
        int64_t(10000000));

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    EXPECT_TRUE(WaitForObserverAsync());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 11 && position.count() < 13);

    // when seeked time is before duration
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-seek-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Seek",
        NULL,
        &m,
        "x",
        int64_t(-20000000));

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    EXPECT_TRUE(WaitForObserverAsync());
    EXPECT_TRUE(onAsyncDoneCalled);
    onAsyncDoneCalled = false;

    std::this_thread::sleep_for(std::chrono::seconds(2));

    position = player->GetPosition();
    EXPECT_TRUE(position.count() > 1 && position.count() < 3);

    // when seeked time is beyond duration
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-seek-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Seek",
        NULL,
        &m,
        "x",
        int64_t(2000000000));

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    EXPECT_TRUE(onNextCalled);
    onNextCalled = false;
}

TEST_F(MPRISTest, SetPositionTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-set-position-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    // Valid Track id
    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-set-position-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "SetPosition",
        NULL,
        &m,
        "ox",
        "/org/mpris/MediaPlayer2/Track/0",
        int64_t(10000000));

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    std::chrono::duration<double> position = player->GetPosition();
    EXPECT_TRUE(position.count() > 9 && position.count() < 11);

    // Invalid Track id
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-set-position-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "SetPosition",
        NULL,
        &m,
        "ox",
        "/org/mpris/MediaPlayer2/TrackList/NoTrack",
        int64_t(20000000));

    EXPECT_GT(r, 0);

    sd_bus_message_unref(m);

    position = player->GetPosition();
    EXPECT_FALSE(position.count() > 19 && position.count() < 21);
}

TEST_F(MPRISTest, PlaybackStatusTest_MPRIS) {
    int r;
    auto player = adk::MediaPlayer::Create("MPRIS-playbackstatus-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    std::string rule;
    rule = "type='signal',";
    rule += "sender='org.mpris.MediaPlayer2.MPRIS-playbackstatus-test',";
    rule += "interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'";

    int ret = sd_bus_add_match(bus, NULL, rule.c_str(), properties_changed_cb, this);
    EXPECT_GT(ret, 0);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    for (;;) {
        r = sd_bus_process(bus, NULL);
        if ((r < 0) || (r > 0 && onPropertiesChanged == true))
            break;

        if (r > 0)
            continue;

        r = sd_bus_wait(bus, (uint64_t)-1);
        if (r < 0)
            break;
    }

    EXPECT_TRUE(onPropertiesChanged);
    onPropertiesChanged = false;

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-playbackstatus-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "PlaybackStatus");

    EXPECT_GT(r, 0);

    const char *playback_status;

    r = sd_bus_message_enter_container(m, 'v', "s");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 's', &playback_status);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(strcmp(playback_status, "Playing"), 0);
}

TEST_F(MPRISTest, PositionTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-position-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    std::this_thread::sleep_for(std::chrono::seconds(2));

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-position-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "Position");

    EXPECT_GT(r, 0);

    int64_t p;

    r = sd_bus_message_enter_container(m, 'v', "x");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'x', &p);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    std::chrono::duration<double> position = std::chrono::microseconds(p);

    EXPECT_TRUE(position.count() > 1 && position.count() < 3);
}

TEST_F(MPRISTest, MetadataTest_MPRIS) {
    int r;
    auto player = adk::MediaPlayer::Create("MPRIS-metadata-test");

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    std::string rule;
    rule = "type='signal',";
    rule += "sender='org.mpris.MediaPlayer2.MPRIS-metadata-test',";
    rule += "interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'";

    int ret = sd_bus_add_match(bus, NULL, rule.c_str(), properties_changed_cb, this);
    EXPECT_GT(ret, 0);

    EXPECT_TRUE(player->SetSource(LOCAL_MEDIA_FILE_LONG));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    for (;;) {
        r = sd_bus_process(bus, NULL);
        if ((r < 0) || (r > 0 && onPropertiesChanged == true))
            break;

        if (r > 0)
            continue;

        r = sd_bus_wait(bus, (uint64_t)-1);
        if (r < 0)
            break;
    }

    EXPECT_TRUE(onPropertiesChanged);
    onPropertiesChanged = false;

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-metadata-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "Metadata");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "a{sv}");
    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "{sv}");
    EXPECT_GT(r, 0);

    int n = 0;
    const char *tag, *value;

    for (;;) {
        r = sd_bus_message_skip(m, "{sv}");

        if (r == 0)
            break;
        n++;
    }

    r = sd_bus_message_rewind(m, 0);
    EXPECT_GT(r, 0);

    while (n > 0) {
        r = sd_bus_message_enter_container(m, SD_BUS_TYPE_DICT_ENTRY, "sv");
        EXPECT_GT(r, 0);

        r = sd_bus_message_read_basic(m, 's', &tag);
        EXPECT_GT(r, 0);

        if (strcmp(tag, "xesam:album") == 0 || strcmp(tag, "xesam:title") == 0 || strcmp(tag, "xesam:url") == 0 || strcmp(tag, "adk:SampleFormat") == 0 || strcmp(tag, "xesam:audioChannels") == 0) {
            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "s");
            EXPECT_GT(r, 0);

            r = sd_bus_message_read_basic(m, 's', &value);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            if (strcmp(tag, "xesam:album") == 0) {
                EXPECT_EQ(strcmp(value, "Dummy-Album"), 0);
            } else if (strcmp(tag, "xesam:title") == 0) {
                EXPECT_EQ(strcmp(value, "Dummy-Title"), 0);
            } else if (strcmp(tag, "xesam:url") == 0) {
                EXPECT_EQ(strcmp(value, DATA_PATH), 0);
            } else if (strcmp(tag, "adk:SampleFormat") == 0) {
                EXPECT_EQ(strcmp(value, "F32LE"), 0);
            } else if (strcmp(tag, "xesam:audioChannels") == 0) {
                EXPECT_EQ(strcmp(value, "1"), 0);
            }
        } else if (strcmp(tag, "mpris:length") == 0) {
            int64_t tmp;

            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "x");
            EXPECT_GT(r, 0);

            r = sd_bus_message_read(m, "x", &tmp);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            EXPECT_EQ(tmp, (int64_t)139319727);
        } else if (strcmp(tag, "xesam:audioBitrate") == 0) {
            int32_t tmp;

            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "i");
            EXPECT_GT(r, 0);

            r = sd_bus_message_read(m, "i", &tmp);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            EXPECT_EQ(tmp, 80000);
        } else if (strcmp(tag, "xesam:audioSampleRate") == 0) {
            double tmp;

            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "d");
            EXPECT_GT(r, 0);

            r = sd_bus_message_read(m, "d", &tmp);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            EXPECT_EQ(tmp, 44100);
        } else if (strcmp(tag, "xesam:artist") == 0 || strcmp(tag, "xesam:genre") == 0) {
            int size = 0;
            std::vector<std::string> list;

            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "as");
            EXPECT_GT(r, 0);

            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_ARRAY, "s");
            EXPECT_GT(r, 0);

            for (;;) {
                r = sd_bus_message_skip(m, "s");

                if (r == 0)
                    break;
                size++;
            }

            r = sd_bus_message_rewind(m, 0);
            EXPECT_GT(r, 0);

            while (size > 0) {
                r = sd_bus_message_read_basic(m, 's', &value);
                EXPECT_GT(r, 0);

                list.push_back(value);

                size--;
            }

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            if (strcmp(tag, "xesam:artist") == 0) {
                EXPECT_EQ(list[0], "Dummy-Artist");
            } else if (strcmp(tag, "xesam:genre") == 0) {
                EXPECT_EQ(list[0], "Rock");
                EXPECT_EQ(list[1], "Jazz");
            }
        } else if (strcmp(tag, "mpris:artUrl") == 0) {
            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "s");
            EXPECT_GT(r, 0);

            r = sd_bus_message_read_basic(m, 's', &value);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            EXPECT_EQ(strcmp(value, "/tmp/cover_art_MPRIS-metadata-test.png"), 0);
        } else if (strcmp(tag, "mpris:trackid") == 0) {
            r = sd_bus_message_enter_container(m, SD_BUS_TYPE_VARIANT, "o");
            EXPECT_GT(r, 0);

            r = sd_bus_message_read_basic(m, 'o', &value);
            EXPECT_GT(r, 0);

            r = sd_bus_message_exit_container(m);
            EXPECT_GT(r, 0);

            EXPECT_EQ(strcmp(value, "/org/mpris/MediaPlayer2/Track/0"), 0);
        } else {
            r = sd_bus_message_skip(m, "v");
            EXPECT_GT(r, 0);
        }

        r = sd_bus_message_exit_container(m);
        EXPECT_GT(r, 0);

        n--;
    }
}

TEST_F(MPRISTest, ControlOnlyPlayerTest_MPRIS) {
    int r;
    auto player = adk::MediaPlayer::Create("MPRIS-control-only-player-test", adk::MediaPlayer::StreamType::ControlOnly);

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    std::string rule;
    rule = "type='signal',";
    rule += "sender='org.mpris.MediaPlayer2.MPRIS-control-only-player-test',";
    rule += "interface='org.freedesktop.DBus.Properties',member='PropertiesChanged'";

    int ret = sd_bus_add_match(bus, NULL, rule.c_str(), properties_changed_cb, this);
    EXPECT_GT(ret, 0);

    // MPRIS play is being called
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-control-only-player-test",
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        "Play",
        NULL,
        &m,
        NULL);

    EXPECT_GT(r, 0);

    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    //MediaPlayer API Play called
    auto res = player->Play();
    EXPECT_TRUE(res == adk::MediaPlayer::Success);

    for (;;) {
        r = sd_bus_process(bus, NULL);
        if ((r < 0) || (r > 0 && onPropertiesChanged == true))
            break;

        if (r > 0)
            continue;

        r = sd_bus_wait(bus, (uint64_t)-1);
        if (r < 0)
            break;
    }

    EXPECT_TRUE(onPropertiesChanged);
    onPropertiesChanged = false;

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-control-only-player-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "PlaybackStatus");

    EXPECT_GT(r, 0);

    const char *playback_status;

    r = sd_bus_message_enter_container(m, 'v', "s");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 's', &playback_status);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(strcmp(playback_status, "Playing"), 0);
}

TEST_F(MPRISTest, VolumeTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-volume-test");

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-volume-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Set",
        NULL,
        &m,
        "ssv",
        "org.mpris.MediaPlayer2.Player",
        "Volume",
        "d",
        0.65);

    EXPECT_GT(r, 0);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-volume-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "Volume");

    EXPECT_GT(r, 0);

    double volume;

    r = sd_bus_message_enter_container(m, 'v', "d");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'd', &volume);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(std::round(volume * 100), 65);
}

TEST_F(MPRISTest, RateTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-rate-test");

    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-rate-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "Rate");

    EXPECT_GT(r, 0);

    double rate;

    r = sd_bus_message_enter_container(m, 'v', "d");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'd', &rate);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(rate, 1.0);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-rate-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Set",
        NULL,
        &m,
        "ssv",
        "org.mpris.MediaPlayer2.Player",
        "Rate",
        "d",
        2.3);

    EXPECT_GT(r, 0);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-rate-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "Rate");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, 'v', "d");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'd', &rate);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(rate, 1.0);
}

TEST_F(MPRISTest, PropertiesTest_MPRIS) {
    auto player = adk::MediaPlayer::Create("MPRIS-properties-test");

    /// Test case for Minimum Rate Property.
    int r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "MinimumRate");

    EXPECT_GT(r, 0);

    double min_rate;

    r = sd_bus_message_enter_container(m, 'v', "d");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'd', &min_rate);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(min_rate, 1.0);

    /// Test case for Maximum Rate Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "MaximumRate");

    EXPECT_GT(r, 0);

    double max_rate;

    r = sd_bus_message_enter_container(m, 'v', "d");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'd', &max_rate);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(max_rate, 1.0);

    /// Test case for CanGoNext Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanGoNext");

    EXPECT_GT(r, 0);

    int can_go_next;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_go_next);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_go_next, 0);

    auto onNext = std::bind(std::mem_fn(&MPRISTest::OnNext), this);
    player->SetNextCb(onNext);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanGoNext");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_go_next);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_go_next, 1);

    /// Test case for CanGoPrevious Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanGoPrevious");

    EXPECT_GT(r, 0);

    int can_go_previous;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_go_previous);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_go_previous, 0);

    auto onPrevious = std::bind(std::mem_fn(&MPRISTest::OnPrevious), this);
    player->SetPreviousCb(onPrevious);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanGoPrevious");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_go_previous);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_go_previous, 1);

    /// Test case for CanPlay Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanPlay");

    EXPECT_GT(r, 0);

    int can_play;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_play);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_play, 1);

    /// Test case for CanPause Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanPause");

    EXPECT_GT(r, 0);

    int can_pause;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_pause);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_pause, 1);

    /// Test case for CanSeek Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanSeek");

    EXPECT_GT(r, 0);

    int can_seek;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_seek);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_seek, 0);

    auto onStateChanged = std::bind(std::mem_fn(&MPRISTest::OnStateChanged), this, _1);
    player->SetOnStateChangedCb(onStateChanged);

    EXPECT_TRUE(player->SetSource("file://" LOCAL_MEDIA_MP4_FILE));

    player->Play();

    EXPECT_TRUE(WaitForObserverSc());
    EXPECT_TRUE(onStateChangedCalled);
    onStateChangedCalled = false;

    EXPECT_EQ(current_state, adk::MediaPlayer::State::Playing);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanSeek");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_seek);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_seek, 1);

    player->Stop();

    /// Test case for CanControl Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanControl");

    EXPECT_GT(r, 0);

    int can_control;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_control);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_control, 1);

    /// Test case for CanLoop Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanLoop");

    EXPECT_GT(r, 0);

    int can_loop;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_loop);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_loop, 0);

    auto onLoopModeChanged = std::bind(std::mem_fn(&MPRISTest::OnLoopModeChanged), this, _1);
    player->SetLoopModeChangeCb(onLoopModeChanged);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanLoop");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_loop);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_loop, 1);

    /// Test case for CanShuffle Property.
    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanShuffle");

    EXPECT_GT(r, 0);

    int can_shuffle;

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_shuffle);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_shuffle, 0);

    auto onShuffleStatusChanged = std::bind(std::mem_fn(&MPRISTest::OnShuffleStatusChanged), this, _1);
    player->SetShuffleStatusChangeCb(onShuffleStatusChanged);

    r = sd_bus_call_method(bus,
        "org.mpris.MediaPlayer2.MPRIS-properties-test",
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "Get",
        NULL,
        &m,
        "ss",
        "org.mpris.MediaPlayer2.Player",
        "CanShuffle");

    EXPECT_GT(r, 0);

    r = sd_bus_message_enter_container(m, 'v', "b");
    EXPECT_GT(r, 0);

    r = sd_bus_message_read_basic(m, 'b', &can_shuffle);
    EXPECT_GT(r, 0);

    r = sd_bus_message_exit_container(m);
    EXPECT_GT(r, 0);

    EXPECT_EQ(can_shuffle, 1);
}
