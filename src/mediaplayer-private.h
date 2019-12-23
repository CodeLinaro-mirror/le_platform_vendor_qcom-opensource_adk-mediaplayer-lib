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

#ifndef _MEDIAPLAYERPRIVATE__H
#define _MEDIAPLAYERPRIVATE__H

#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include <glib-unix.h>

#ifdef BASEMACHINE_qcs40x
#    include <systemdq/sd-bus.h>
#endif

#ifdef BASEMACHINE_IPQx
#    include <gio/gio.h>
#    include <glib-unix.h>
#    include <glib.h>
#endif

#define ENABLE_LIVE_SRC 1
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <thread>

#include <adk/config/config.h>
#include <adk/mediaplayer.h>

#define MAXRATE 384000

namespace adk {

class MediaPlayerPrivate {
 private:
    GstPipeline *pipeline = NULL;
    GstCaps *caps = NULL;
    GstElement *pulse_sink = NULL;
    GstElement *play_sink = NULL;
    GstElement * pulse_direct_src = NULL;
    GstElement * pulsesrc = NULL;
    GstElement * caps_filter;
    GstElement *dolby_postproc_bin = NULL;
    GstElement *datdownmix = NULL;
    GstElement *dap = NULL;
    GstElement *audioresampler = NULL;
    GstElement *virtualx_postproc_bin = NULL;
    GstElement *soundx;
    GstElement *mcdyn;
    gboolean is_dap_plugin_available;
    gboolean is_soundx_plugin_available;
    gboolean is_mcdyn_plugin_available;
    bool isPcm = false;
    bool isDsd = false;
    GstElement *uridecodebin = NULL;
    GstAppSrc *appsrc = NULL;
    bool set_source_buffer_ = false;
    bool is_raw_format_ = false;
    bool is_wake_lock_ = false;

    std::thread thread;
    std::mutex mutex;
    std::condition_variable cond;
    volatile bool thread_running = false;
    std::unique_lock<std::mutex> lock;

    GMainLoop *main_loop;
    GMainContext *thread_main_context;
    GSource *source = NULL;

#ifdef BASEMACHINE_qcs40x
    sd_bus_slot *slot = NULL, *player_slot = NULL, *vm_match_slot = NULL;
    sd_bus *d_bus = NULL;
#endif

#ifdef BASEMACHINE_IPQx
    GDBusConnection *connection = NULL;
    GDBusProxy *proxy = NULL;
    guint dbus_id = 0;
    guint registration_id = 0;
#endif

    std::map<MediaPlayer::Tag, std::string> metadata;
    MediaPlayer::StreamType stream_type;
    std::string app_name;
    MediaPlayer::State control_only_mediaplayer_state;
    bool mute_state = false;
    double volume = 1.0;
    bool local_cover_art = false;
    std::chrono::nanoseconds seek_offset = std::chrono::nanoseconds(0);
    bool skip_async = false;
    MediaPlayer::LoopMode loop_mode_ = MediaPlayer::LoopMode::None;
    bool shuffle_status_ = false;
    bool compressed_offload_flag = false;
    std::unique_ptr<adk::config::Config> config_;
    bool higher_sample_rate_flag = false;

    double rate_ = 1.0;
    double min_rate_ = 1.0;
    double max_rate_ = 1.0;
    int channel_count = 1;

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
    std::function<void(void)> onPlay;
    std::function<void(void)> onPause;
    std::function<void(void)> onStop;
    std::function<void(double)> onRateChangeRequest;

    void WakeLockToggle(bool lock, std::string lock_name, int delay_ms);
    void create_virtualx_postproc_bin();
    void create_dolby_postproc_bin();

 public:
    MediaPlayerPrivate();
    ~MediaPlayerPrivate();
    bool Init(std::string app_name, MediaPlayer::StreamType type, MediaPlayer::Flags flags, MediaPlayer::Properties props);
    bool SetSource(std::string deviceName, std::string deviceInfo);
    bool SetSource(std::string uri);
    bool SetSource(MediaPlayer::MediaInfo info, std::function<void(size_t size)> needDataCb, std::function<void(uint64_t offset)> seekDataCb, std::function<void(void)> enoughDataCb);
    bool SetSource(std::function<void(size_t size)> needDataCb, std::function<void(uint64_t size)> seekDataCb, std::function<void(void)> enoughDataCb);
    bool PushBuffer(void *data, size_t size);
    bool PushBuffer(void *data, size_t size, std::chrono::nanoseconds duration, std::chrono::nanoseconds timestamp);
    bool PushEndOfStream();
    size_t GetBufferLevel();
    bool Next();
    bool Previous();
    MediaPlayer::LoopMode GetLoopMode();
    void SetLoopMode(MediaPlayer::LoopMode mode);
    bool GetShuffleStatus();
    void SetShuffleStatus(bool status);
    MediaPlayer::Result Play();
    MediaPlayer::Result Pause();
    MediaPlayer::Result Stop();
    void SetSupportedRateRange(double min, double max);
    void SetRateRequest(double rate);
    double GetPlaybackRate();
    double GetMinPlaybackRate();
    double GetMaxPlaybackRate();
    bool SetRate(double rate);
    bool SetRate(double rate, std::chrono::seconds position);
    bool SetRate(double rate, uint64_t offset);
    std::chrono::nanoseconds GetDuration();
    std::chrono::nanoseconds GetPosition();
    MediaPlayer::Result Seek(std::chrono::nanoseconds position);
    MediaPlayer::State GetState();
    std::tuple<MediaPlayer::State, MediaPlayer::Result> GetCurrentState();
    bool IsSeekable();
    std::map<MediaPlayer::Tag, std::string> GetMetadata();
    void SetMetadata(std::map<MediaPlayer::Tag, std::string> metadata);
    bool GetMute();
    bool SetMute(bool value);
    double GetVolume();
    bool SetVolume(double value);
    void SetOnErrorCb(std::function<void(MediaPlayer::ErrorType error_type, std::string error_msg, std::string debug_msg)> onErrorCb);
    void SetOnEndOfStreamCb(std::function<void(void)> onEndOfStreamCb);
    void SetOnAsyncDoneCb(std::function<void(void)> onAsyncDoneCb);
    void SetOnStateChangedCb(std::function<void(MediaPlayer::State new_state)> onStateChangedCb);
    void SetOnMetadataChangedCb(std::function<void(void)> onMetadataChangedCb);
    void SetNextCb(std::function<void(void)> onNextCb);
    void SetPreviousCb(std::function<void(void)> onPreviousCb);
    void SetLoopModeChangeCb(std::function<void(MediaPlayer::LoopMode)> onLoopModeChangeCb);
    void SetShuffleStatusChangeCb(std::function<void(bool)> onShuffleStatusChangeCb);
    void SetBufferingCb(std::function<void(unsigned int buffering_percent)> onBufferingCb);
    void SetOnMuteUpdatedCb(std::function<void(bool mute_state)> onMuteUpdatedCb);
    void SetOnVolumeUpdatedCb(std::function<void(double volume)> onVolumeUpdatedCb);
    void SetPlayCb(std::function<void(void)> onPlayCb);
    void SetPauseCb(std::function<void(void)> onPauseCb);
    void SetStopCb(std::function<void(void)> onStopCb);
    void SetOnRateChangeRequestCallback(std::function<void(double)> onRateChangeRequestCb);

    void SystemWakeLockToggle(bool lock);
    MediaPlayer::State StateToEnum(GstState state);
    void MetadataChanged();
    void StateChanged(MediaPlayer::State state);
    void PlaybackStatusChanged(MediaPlayer::State state);
    void ControlOnlyStateChanged(MediaPlayer::State state);
    static gboolean BusCallback(GstBus *bus, GstMessage *msg, gpointer data);
    static gboolean MainloopIsRunning(MediaPlayerPrivate *priv);
    int DBusInit();
    void MPRISInit();
    void EmitSeekedSignal(gint64 value);
    void EmitPropertyChangeSignal(std::string property);
    static void MainloopThread(MediaPlayerPrivate *priv);
    const char *EnumToString(MediaPlayer::StreamType type);
    MediaPlayer::Result GstToMediaPlayerResult(GstStateChangeReturn ret);
    bool GstFlowReturnToBool(GstFlowReturn ret);
    static void FillMetadata(const GstTagList *list, const gchar *tag, gpointer user_data);
    void ClearMetadata();
    void InitGlobalSetting();
    void InitialiseMuteStatus();
    void InitialiseVolumeStatus();
    static void NeedDataCb(GstAppSrc *src, guint size, gpointer user_data);
    static void EnoughDataCb(GstAppSrc *src, gpointer user_data);
    static gboolean SeekDataCb(GstAppSrc *src, guint64 offset, gpointer user_data);
    static void SourceSetup(GstElement *pipeline, GstElement *source, gpointer user_data);
    static void UriDecodeBinPadAdded(GstElement *dec, GstPad *pad, gpointer data);
    void DBusDeinit();
    static void ElementSetupCb(GstElement *pipeline, GstElement *element, gpointer user_data);
    static void DecodebinPadAddedCb(GstElement *element, GstPad *pad, gpointer data);
    bool CanLoop();
    bool CanShuffle();
    bool CanGoNext();
    bool CanGoPrevious();
    MediaPlayer::StreamType GetStreamType();
    bool PlayCb();
    bool PauseCb();
    bool StopCb();
    void SetHigherSampleRate(bool flag);

    // SD Bus method handlers.
#ifdef BASEMACHINE_qcs40x
    static gboolean ProcessDBusRequest(gint fd, GIOCondition cond, gpointer user_data);
    static int InitMuteCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int InitVolumeCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int PropertiesChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err);
    static int MethodHandlerCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
#endif

    // GDBUS method handlers.
#ifdef BASEMACHINE_IPQx
    static gboolean GDBusInit(gpointer user_data);
    static void on_name_acquired(GDBusConnection *connection, const gchar *name, gpointer user_data);
    static void on_bus_acquired(GDBusConnection *connection, const gchar *name, gpointer user_data);
    static void on_name_lost(GDBusConnection *connection, const gchar *name, gpointer user_data);
    static GDBusProxy *CreateProxy(GDBusConnection *connection, std::string service, std::string object_path, std::string interface);
    static void GDBusPropertiesChangedCb(GDBusConnection *connection, const gchar *sender_name, const gchar *object_path,
        const gchar *interface_name, const gchar *signal_name, GVariant *parameters, gpointer user_data);
    void UpdateProperty(std::string name);
#endif
};
}  // namespace adk

#endif
