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

#include "mediaplayer-private.h"

#include <adk/mediaplayer.h>

#include <cinttypes>
#include <cmath>
#include <iostream>

#define TMP_PATH "/tmp"

#include <syslog.h>

#include <fstream>

/* WakeLock macros*/
#define MAX_WAKE_LOCK_COMMAND_STRING 100
#define WAKELOCK_NO_TIMEOUT 0
#define WAKELOCK_RELEASE_AFTER_3_SEC 3000000000

GST_DEBUG_CATEGORY(mediaplayerlib_debug);
#define LOGTAG "MEDIAPLAYER_PRIVATE "

typedef struct {
    int32_t     status;     /* Transaction status (unused for command, used for reply) */
    uint32_t    psize;      /* Parameter size */
    uint32_t    vsize;      /* Value size */
    char        data[];     /* Start of Parameter + Value data */
} pa_qti_effect_param_t;

/* Data structure for MELODXOVER_PARAM_ENABLE */
typedef struct audproc_xover_enable_param_t {
    uint16_t enable;
    uint16_t reserved;
} audproc_xover_enable_param_t;

/* Data structure for MELODMULTIBANDLIMITER_PARAM_ENABLE */
typedef struct audproc_multibandlimiter_enable_param_t {
    uint16_t enable;
    uint16_t reserved;
} audproc_multibandlimiter_enable_param_t;

/* Data structure for MELODVOICEPLUS_PARAM_ENABLE */
typedef struct audproc_voiceplus_enable_param_t {
    uint16_t enable;
    uint16_t reserved;
} audproc_voiceplus_enable_param_t;

/* Data structure for MELODVOICEPLUS_PARAM_SETUP */
typedef struct audproc_voiceplus_setup_param_t {
    uint16_t speechDetect;
    uint16_t effectStrength;
    uint16_t effectScaleLR;
    uint16_t effectScaleC;
    uint16_t centerGain;
    uint16_t fcMin;
} audproc_voiceplus_setup_param_t;

/* Data structure for MELODBASSPLUS_PARAM_ENABLE */
typedef struct audproc_bassplus_enable_param_t {
    uint16_t enable;
    uint16_t reserved;
} audproc_bassplus_enable_param_t;

/* Data structure for MELODBASSPLUS_PARAM_SETUP */
typedef struct audproc_bassplus_setup_param_t {
    uint16_t center_freq;
    uint16_t ref_level;
    uint16_t max_dynamic_gain;
    uint16_t bass_content;
    uint16_t harmonic_content;
    uint16_t reserved;
} audproc_bassplus_setup_param_t;


typedef struct {
    guint32 timeLow;
    guint16 timeMid;
    guint16 timeHiAndVersion;
    guint16 clockSeq;
    guint8 node[6];
} effect_uuid_t;

typedef struct {
    effect_uuid_t uuid;
    guint32 cmd_size;
    void *cmd_data;
    guint32 reply_size;
    void *reply_data;
} effect_param_payload_t;

typedef struct {
    gint32     status;     /* Transaction status (unused for command, used for reply) */
    guint32    psize;      /* Parameter size */
    guint32    vsize;      /* Value size */
    gchar      data[];     /* Start of Parameter + Value data */
} effect_param_t;

namespace adk {
MediaPlayerPrivate::MediaPlayerPrivate() {
    config_ = adk::config::Config::Create(CONFIG_FILENAME);
#ifdef MELOD_DOLBY_PP_PLUGINS
    InitPPPropMatchTables();
    DapPropInitialize();
    MelodPropInitialize();
    InitDbusPPInfo();
#endif
    InitDelayTables();
    SetPropertiesFromDB();
}

MediaPlayerPrivate::~MediaPlayerPrivate() {
    if (pipeline_)
        gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_NULL);

    if (main_loop_)
        g_main_loop_quit(main_loop_);

    // Wait until the thread has actually shut down
    if (thread_.joinable())
        thread_.join();

    if (main_loop_)
        g_main_loop_unref(main_loop_);

    if (thread_main_context_)
        g_main_context_unref(thread_main_context_);

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    DBusDeinit();
#endif

    if (source_) {
        g_source_destroy(source_);
        g_source_unref(source_);
    }

    if (appsrc_)
        gst_object_unref(appsrc_);

    if (pipeline_)
        gst_object_unref(GST_OBJECT(pipeline_));

    ClearMetadata();

    if (sink_props_)
        gst_structure_free(sink_props_);
}

void MediaPlayerPrivate::WakeLockToggle(
    bool lock, std::string lock_name, int delay_ms) {
    if (lock_name.empty())
        return;
    syslog(LOG_INFO, "Wakelock: %s, status:%s, timeout:%dms \n",
        lock_name.c_str(), lock ? "lock" : "unlock", delay_ms);
    ADK_LOG_INFO(LOGTAG "Wakelock: %s, status:%s, timeout:%ums \n",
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

    if (wakelock_file.bad()) {
        syslog(LOG_INFO, "Failed to acquire %s %s \n", lock_name.c_str(),
            lock ? "lock" : "unlock");
        ADK_LOG_INFO(LOGTAG "Failed to acquire %s %s \n", lock_name.c_str(),
            lock ? "lock" : "unlock");
    } else {
        syslog(LOG_INFO, "Success to acquire %s %s\n", lock_name.c_str(),
            lock ? "lock" : "unlock");
        ADK_LOG_INFO(LOGTAG "Success to acquire %s %s\n", lock_name.c_str(),
            lock ? "lock" : "unlock");
    }
    wakelock_file.close();
}

void MediaPlayerPrivate::SystemWakeLockToggle(bool lock) {
    std::string lock_name = "mediaplayer_" + app_name_;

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

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    EmitPropertyChangeSignal("Metadata");
#endif
}

void MediaPlayerPrivate::StateChanged(MediaPlayer::State state) {
    if (onStateChanged) {
        onStateChanged(state);
    }

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    EmitPropertyChangeSignal("PlaybackStatus");
    if (state == MediaPlayer::State::Playing) {
        // This may make this player the active player, so we need to tell AM
        // about our own offset
        EmitPropertyChangeSignal("TTPOffset");
    }
#endif
}

void MediaPlayerPrivate::PlaybackStatusChanged(MediaPlayer::State state) {
    control_only_mediaplayer_state_ = state;

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    EmitPropertyChangeSignal("PlaybackStatus");
    if (state == MediaPlayer::State::Playing) {
        // This may make this player the active player, so we need to tell AM
        // about our own offset
        EmitPropertyChangeSignal("TTPOffset");
    }
#endif
}

void MediaPlayerPrivate::ControlOnlyStateChanged(MediaPlayer::State state) {
    if (onStateChanged) {
        onStateChanged(state);
    }
}

gboolean MediaPlayerPrivate::BusCallback(
    GstBus *bus G_GNUC_UNUSED, GstMessage *msg, gpointer data) {
    auto priv = (MediaPlayerPrivate *)data;

    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_ERROR: {
            gchar *debug;
            GError *error;

#ifdef DUALMONO_ENABLED
            /* Reset the is_current_stream_dual_mono variable*/
            priv->dual_mono_info_.is_current_stream_dual_mono = FALSE;
#endif /* DUALMONO_ENABLED */

            gst_message_parse_error(msg, &error, &debug);
            GST_CAT_ERROR(GST_CAT_DEFAULT, " %s, ERROR from element %s: %s", __func__,
                GST_OBJECT_NAME(msg->src), error->message);
            GST_CAT_ERROR(GST_CAT_DEFAULT, " %s, ERROR Debugging info: %s", __func__,
                (debug) ? debug : "none");
            ADK_LOG_ERROR(LOGTAG " %s, ERROR from element %s: %s", __func__,
                GST_OBJECT_NAME(msg->src), error->message);
            ADK_LOG_ERROR(LOGTAG "%s, Error Domain is %s and Error code is %d",
                __func__, g_quark_to_string(error->domain), error->code);
            ADK_LOG_ERROR(LOGTAG " %s, ERROR Debugging info: %s", __func__,
                (debug) ? debug : "none");
            if (priv->is_live_src_) {
                gboolean format_changed = FALSE;
                const char *property = "sync";
                if (!g_strcmp0(error->message,
                        "Disconnected: Connection terminated")) {
                    GST_CAT_DEBUG(
                        GST_CAT_DEFAULT, "Disconnected: Connection terminated");
                    ADK_LOG_DEBUG(LOGTAG " Disconnected: Connection terminated");
                    format_changed = TRUE;
                } else if (!g_strcmp0(
                               error->message, "Disconnected: Entity killed")) {
                    GST_CAT_DEBUG(
                        GST_CAT_DEFAULT, "Disconnected: Entity killed");
                    format_changed = TRUE;
                    ADK_LOG_ERROR(LOGTAG "Disconnected: Entity killed\n");
                    priv->StateChanged(MediaPlayer::State::Stopped);
                } else if (!g_strcmp0(error->message,
                               "Failed to connect stream: Timeout")) {
                    GST_CAT_DEBUG(
                        GST_CAT_DEFAULT, "Failed to connect stream: Timeout");
                    ADK_LOG_DEBUG(LOGTAG "Failed to connect stream: Timeout");
                    /* Try to reopen the device if exists */
                    format_changed = TRUE;
                } else if (g_error_matches(error, GST_LIBRARY_ERROR,
                               GST_LIBRARY_ERROR_INIT)) {
                    /* This case is specifically for DTS & DD 2ch/48kHz clips if
                     * license validation fails. Format change can happen
                     * between DTX DVD & Dolby Digital without stream restart.
                     * Pipeline goes to NULL state on error if module init
                     * fails. Audio will be mute until we switch to a file where
                     * stream restart happens ie., DDP, THD, MAT (transmission
                     * rate in 192kHz). But if switch between AC3 & DTS, we are
                     * in a dead lock and audio will be mute.
                     */
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "%s", error->message);
                    ADK_LOG_ERROR(LOGTAG "%s: ERROR:%s", __func__, error->message);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return false;
                } else if (g_error_matches(error, GST_STREAM_ERROR,
                               GST_STREAM_ERROR_DECODE)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "%s", error->message);
                    ADK_LOG_ERROR(LOGTAG "%s: %s", __func__, error->message);

                    if (priv->cur_stream_type_ == GST_STREAM_TYPE_ENCODED) {
#ifdef MELOD_DOLBY_PP_PLUGINS
                        if (GST_ELEMENT_CAST(msg->src) == priv->livesrc_decoders_.ddpdec) {
                            if ((priv->cur_codec_type_ == GST_CODEC_TYPE_DD)
                                || (priv->cur_codec_type_
                                    == GST_CODEC_TYPE_DDP)) {
                                GST_CAT_ERROR(GST_CAT_DEFAULT,
                                    "Error from DD/DDP decoder, [ENCODED->UNKNOWN]");
                                ADK_LOG_ERROR(LOGTAG
                                    "Error from DD/DDP decoder, [ENCODED->UNKNOWN]");

                                /* Check for encoded audio in dolby stream
                                 * detector */
                                g_object_set(G_OBJECT(priv->livesrc_parsers_.stream_detect),
                                    property, TRUE, NULL);
                                /* Raise Unknown stream type signal */
                                priv->stream_type_changed(GST_STREAM_TYPE_ERROR,
                                    priv->cur_codec_type_);
                                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                                priv->pipeline_mutex_.unlock();
                            }
                        } else if (GST_ELEMENT_CAST(msg->src)
                            == priv->livesrc_decoders_.dtsxdec) {
                            if (priv->cur_codec_type_ == GST_CODEC_TYPE_DTSX) {
                                GST_CAT_ERROR(GST_CAT_DEFAULT,
                                    "Error from DTSX decoder, [ENCODED->UNKNOWN]");
                                ADK_LOG_ERROR(LOGTAG "Error from DTSX decoder,[ENCODED->UNKNOWN]");

                                /* Check for encoded audio in dolby stream detector */
                                g_object_set(G_OBJECT(priv->livesrc_parsers_.stream_detect),
                                    property, TRUE, NULL);

                                /* Raise Unknown stream type signal */
                                priv->stream_type_changed(GST_STREAM_TYPE_ERROR,
                                    priv->cur_codec_type_);
                            }
                        } else {
                            /* TODO: for MAT/THD, we are seeing unexpected
                             * errors which we are analyzing */
                            GST_CAT_ERROR(GST_CAT_DEFAULT,
                                "Current codec and decoder error doesn't match");
                            ADK_LOG_ERROR(LOGTAG "Current codec and decoder error doesn't match");

                            /* Raise Unknown stream type signal */
                            priv->stream_type_changed(GST_STREAM_TYPE_ERROR,
                                priv->cur_codec_type_);
                        }
#endif
                    } else if (priv->cur_stream_type_ == GST_STREAM_TYPE_PCM) {
                        /* PCM detector is linked in pipeline */
                        if (GST_ELEMENT_CAST(msg->src) == priv->livesrc_decoders_.dtsxdec) {
                            if (priv->cur_codec_type_
                                == GST_CODEC_TYPE_DTSX) {
                                GST_CAT_ERROR(GST_CAT_DEFAULT,
                                    "Error from DTSX decoder [PCM->UNKNOWN]");
                                ADK_LOG_ERROR(LOGTAG "Error from DTSX decoder [PCM->UNKNOWN]");

                                /* Check for valid DTS audio in pcm stream
                                     * detector */
                                g_object_set(
                                    G_OBJECT(priv->livesrc_parsers_.pcm_stream_detect),
                                    property, TRUE, NULL);

                                /* Raise Unknown stream type signal */
                                priv->stream_type_changed(GST_STREAM_TYPE_ERROR,
                                    priv->cur_codec_type_);
                            }
                        } else {
                            GST_CAT_ERROR(GST_CAT_DEFAULT,
                                "Current codec and decoder error doesn't match");
                            ADK_LOG_ERROR(LOGTAG "Current codec and decoder error doesn't match");

                            /* Raise Unknown stream type signal */
                            priv->stream_type_changed(GST_STREAM_TYPE_ERROR,
                                priv->cur_codec_type_);
                        }
                    }

                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Restarting Pipeline..");
                    ADK_LOG_DEBUG(LOGTAG "%s: Restarting Pipeline..", __func__);
                    gst_element_set_state(
                        GST_ELEMENT(priv->pipeline_), GST_STATE_NULL);
                    gst_element_set_state(
                        GST_ELEMENT(priv->pipeline_), GST_STATE_PLAYING);

                    return TRUE;

                } else if (g_error_matches(error, GST_CORE_ERROR,
                               GST_CORE_ERROR_MISSING_PLUGIN)) {
                    ADK_LOG_ERROR(LOGTAG "%s: Current stream is not supported", __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                } else {
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "Pipeline set to NULL");
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "error %s from %s",
                        error->message, GST_OBJECT_NAME(msg->src));
                    ADK_LOG_ERROR(LOGTAG "Pipeline set to NULL, error %s from %s",
                        error->message, GST_OBJECT_NAME(msg->src));
                }
#if 0
                gst_element_set_state(priv->pipeline_, GST_STATE_NULL);
                priv->device_status = GST_DEVICE_INACTIVE;
#endif
                ADK_LOG_ERROR(LOGTAG "MPL error clean up\n");
                // The pipeline clean up logic for different type of MPL instances is handled in Stop()
                priv->Stop();
            }
            if (priv->onError)
                priv->onError(
                    MediaPlayer::ErrorType::GENERAL, error->message, debug);

            g_error_free(error);
            g_free(debug);
            break;
        }

        case GST_MESSAGE_ASYNC_DONE: {
            if (priv->onAsyncDone) {
                if (priv->skip_async_) {
                    priv->skip_async_ = false;
                } else {
                    priv->onAsyncDone();
                }
            }
            break;
        }

        case GST_MESSAGE_EOS: {
            if (priv->onEndOfStream)
                priv->onEndOfStream();

#ifdef DUALMONO_ENABLED
            /* Reset the is_current_stream_dual_mono variable*/
            priv->dual_mono_info_.is_current_stream_dual_mono = FALSE;
#endif /* DUALMONO_ENABLED */

            /// Note: Releasing wake lock after EOS.
            /// Cases of playlist, loop and shuffle mode should be handled from
            /// within the App
            if (priv->is_wake_lock_) {
                priv->is_wake_lock_ = false;
                priv->SystemWakeLockToggle(priv->is_wake_lock_);
            }
            ADK_LOG_ERROR(LOGTAG "EOS \n");
            break;
        }

        case GST_MESSAGE_STATE_CHANGED: {
            {
                GstState new_state, pending_state, old_state;
                gst_message_parse_state_changed(
                    msg, &old_state, &new_state, &pending_state);
                ADK_LOG_DEBUG(LOGTAG " %s, Element %s changed state from %s to %s -- pending: %s\n", __func__,
                    GST_OBJECT_NAME (msg->src), gst_element_state_get_name (old_state),
                    gst_element_state_get_name (new_state), gst_element_state_get_name (pending_state));
            }
            if (GST_MESSAGE_SRC(msg) == GST_OBJECT(priv->pipeline_)) {
                GstState new_state, pending_state, old_state;
                gst_message_parse_state_changed(
                    msg, &old_state, &new_state, &pending_state);
                /// Aquire the wake lock.
                if ((pending_state == GST_STATE_PLAYING
                        || new_state == GST_STATE_PLAYING)
                    && (!priv->is_wake_lock_)) {
                    priv->is_wake_lock_ = true;
                    priv->SystemWakeLockToggle(priv->is_wake_lock_);
                }
                /// Release the wake lock.
                if ((old_state == GST_STATE_PLAYING) && (priv->is_wake_lock_)) {
                    priv->is_wake_lock_ = false;
                    priv->SystemWakeLockToggle(priv->is_wake_lock_);
                }
                if (new_state == GST_STATE_PAUSED
                    && pending_state == GST_STATE_PLAYING) {
                    auto start = priv->seek_offset_.count();
                    if (start) {
                        if (gst_element_seek(GST_ELEMENT(priv->pipeline_), 1.0,
                                GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH,
                                GST_SEEK_TYPE_SET, start, GST_SEEK_TYPE_NONE,
                                GST_CLOCK_TIME_NONE)) {
                            priv->skip_async_ = true;
                        }
                        priv->seek_offset_ = std::chrono::nanoseconds(0);
                    }
                }

                if (pending_state == GST_STATE_VOID_PENDING) {
                    switch (new_state) {
                        case GST_STATE_PLAYING:
                            priv->StateChanged(MediaPlayer::State::Playing);
                            ADK_LOG_DEBUG(LOGTAG "GST_STATE_PLAYING");

                            if (priv->is_live_src_) {
                                /*TBD handle streamtype change in
                                    livesource usecase */
                            }

                            if (priv->pipeline_graph_enable_) {
                                ADK_LOG_INFO("%s, pipeline graph is enabled", __func__);
                                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s, pipeline graph is enabled", __func__);
                                static char *pipeline_graph_filename = "LSS_PIPELINE_PLAYING";
                                GST_DEBUG_BIN_TO_DOT_FILE_WITH_TS(GST_BIN(priv->pipeline_), GST_DEBUG_GRAPH_SHOW_ALL, pipeline_graph_filename);
                            }
                            break;
                        case GST_STATE_PAUSED:
                            priv->StateChanged(MediaPlayer::State::Paused);
                            break;

                        case GST_STATE_NULL:
                            priv->StateChanged(MediaPlayer::State::Stopped);

                        case GST_STATE_READY:

                        default:
                            // We don't handle these here
                            break;
                    }
                }
            }
#ifdef DUALMONO_ENABLED
            else if ((!g_strcmp0(GST_OBJECT_NAME(msg->src), "decodebin"))) {
                GstState new_state, pending_state, old_state;
                gst_message_parse_state_changed(
                    msg, &old_state, &new_state, &pending_state);
                /* If current stream is dual mono, then update pipeline with dual mono bin */
                if (new_state == GST_STATE_PLAYING) {
                    ADK_LOG_INFO("%s decoderbin in playing, update dual mono bin\n", __func__);
                    priv->update_dual_mono_bin(priv);
                }
            }
#endif /* DUALMONO_ENABLED */
            else if (GST_MESSAGE_SRC(msg) == GST_OBJECT(priv->pulsedirectsink_)) {
                GstState new_state, pending_state, old_state;
                gst_message_parse_state_changed(
                    msg, &old_state, &new_state, &pending_state);
                if (new_state == GST_STATE_PLAYING) {
                    ADK_LOG_INFO("%s, pulsedirectsink in playing\n", __func__);
                    if (priv->is_live_src_) {
                        /* stream type change in livesource usecase */
                        priv->stream_type_changed(priv->cur_stream_type_,
                                priv->cur_codec_type_);
                        if (priv->pipeline_graph_enable_) {
                            ADK_LOG_INFO("%s, pipeline graph is enabled", __func__);
                            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s, pipeline graph is enabled", __func__);
                            static char *pipeline_graph_filename_pdsink = "LSS_PULSEDIRECTSINK_PLAYING";
                            GST_DEBUG_BIN_TO_DOT_FILE_WITH_TS(GST_BIN(priv->pipeline_), GST_DEBUG_GRAPH_SHOW_ALL, pipeline_graph_filename_pdsink);
                        }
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
            gst_element_set_state(GST_ELEMENT(priv->pipeline_), state);
            break;
        }

        case GST_MESSAGE_APPLICATION:
        {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Sequence#d %d Got %s from %s..\n",
                    GST_MESSAGE_SEQNUM(msg),
                    GST_MESSAGE_TYPE_NAME(msg),
                    GST_MESSAGE_SRC_NAME(msg));
#ifdef DUALMONO_ENABLED
            if (gst_message_has_name (msg, "isDualMono")) {
                /* Set the is_current_stream_dual_mono variable*/
                priv->dual_mono_info_.is_current_stream_dual_mono = TRUE;
            }
#endif /* DUALMONO_ENABLED */
            if (gst_message_has_name (msg, "AAC_stream_switch")) {
                ADK_LOG_INFO(LOGTAG "%s: AAC_stream_switch", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: AAC_stream_switch", __func__);
                priv->RestartOnAACStreamSwitch();
            }
            if(gst_message_has_name (msg, "drift")) {
                 const GstStructure *s;
                 s = gst_message_get_structure(msg);
                 priv->drift_value_ = g_value_get_double(gst_structure_get_value(s,"drift_value"));
                 ADK_LOG_INFO("Recieved drift value %lf", priv->drift_value_);
#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
                 priv->EmitPropertyChangeSignal("drift");
#endif /* BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx */
            }
            break;
        }

        default:
            break;
    }

    return TRUE;
}

gboolean MediaPlayerPrivate::MainloopIsRunning(MediaPlayerPrivate *priv) {
    // Wake up Create() now that the mainloop is running
    priv->thread_running_ = true;
    priv->cond_.notify_one();

    return FALSE;
}

void MediaPlayerPrivate::MainloopThread(MediaPlayerPrivate *priv) {
    g_main_context_push_thread_default(priv->thread_main_context_);

    auto *idle_source = g_idle_source_new();
    g_source_set_callback(idle_source,
        (GSourceFunc)MediaPlayerPrivate::MainloopIsRunning, priv, NULL);
    g_source_attach(idle_source, priv->thread_main_context_);

    if (priv->stream_type_ != MediaPlayer::StreamType::ControlOnly) {
        auto *bus = gst_pipeline_get_bus(priv->pipeline_);
        gst_bus_add_watch(bus, MediaPlayerPrivate::BusCallback, priv);
        gst_object_unref(bus);
    }

    g_main_loop_run(priv->main_loop_);

#ifdef DUALMONO_ENABLED
    g_mutex_clear (&(priv->dual_mono_info_.mutex));
    g_mutex_clear (&(priv->dual_mono_info_.mutex_de_interleave));
    g_cond_clear (&(priv->dual_mono_info_.cond));
#endif /* DUALMONO_ENABLED */

    g_source_destroy(idle_source);
    g_main_context_pop_thread_default(priv->thread_main_context_);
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

MediaPlayer::Result MediaPlayerPrivate::GstToMediaPlayerResult(
    GstStateChangeReturn ret) {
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

void MediaPlayerPrivate::FillMetadata(
    const GstTagList *list, const gchar *tag, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    int num = gst_tag_list_get_tag_size(list, tag);

    for (int i = 0; i < num; i++) {
        const GValue *val;
        GstSample *sample;
        GstBuffer *buf;
        GstMapInfo map;

        val = gst_tag_list_get_value_index(list, tag, i);

        if ((strcmp(tag, "album") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata_[MediaPlayer::Tag::Album] = g_value_get_string(val);

        if ((strcmp(tag, "artist") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata_[MediaPlayer::Tag::Artist] = g_value_get_string(val);

        if ((strcmp(tag, "bitrate") == 0) && G_VALUE_HOLDS_UINT(val)) {
            guint bitrate = g_value_get_uint(val);
            priv->metadata_[MediaPlayer::Tag::AudioBitrate] =
                std::to_string(bitrate);
        }

        if ((strcmp(tag, "genre") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata_[MediaPlayer::Tag::Genre] = g_value_get_string(val);

        if ((strcmp(tag, "title") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata_[MediaPlayer::Tag::Title] = g_value_get_string(val);

        if ((strcmp(tag, "location") == 0) && G_VALUE_HOLDS_STRING(val))
            priv->metadata_[MediaPlayer::Tag::Url] = g_value_get_string(val);

        if ((strcmp(tag, "image") == 0) && GST_VALUE_HOLDS_SAMPLE(val)) {
            sample = gst_value_get_sample(val);
            buf = gst_sample_get_buffer(sample);
            gst_buffer_map(buf, &map, GST_MAP_READ);

            GstCaps *caps = gst_sample_get_caps(sample);

            std::string str =
                gst_structure_get_name(gst_caps_get_structure(caps, 0));
            // Here expectation is that data in GstSample is always of type
            // "image/xx"
            std::string format = str.substr(str.find("/") + 1);

            if (!format.empty()) {
                std::ofstream file(
                    TMP_PATH "/cover_art_" + priv->app_name_ + "." + format,
                    std::ofstream::out);
                file.write((char *)map.data, map.size);

                priv->local_cover_art_ = true;
            }

            gst_buffer_unmap(buf, &map);

            priv->metadata_[MediaPlayer::Tag::CoverArt] =
                TMP_PATH "/cover_art_" + priv->app_name_ + "." + format;
        }
    }
}

void MediaPlayerPrivate::ClearMetadata() {
    if (local_cover_art_ == true) {
        // Delete Cover Art only if it's generated by MediaPlayer Library.
        std::remove(metadata_[MediaPlayer::Tag::CoverArt].c_str());
        local_cover_art_ = false;
    }

    if (!metadata_.empty())
        metadata_.clear();
}

void MediaPlayerPrivate::InitGlobalSetting() {
#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    /// Gets the initial value of Mute status.
    InitialiseMuteStatus();

    /// Gets the initial value of Volume.
    InitialiseVolumeStatus();
#endif
    return;
}

void MediaPlayerPrivate::NeedDataCb(
    GstAppSrc *src G_GNUC_UNUSED, guint size, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;

    if (priv->needData)
        priv->needData(size);
}

void MediaPlayerPrivate::EnoughDataCb(
    GstAppSrc *src G_GNUC_UNUSED, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;

    if (priv->enoughData)
        priv->enoughData();
}

gboolean MediaPlayerPrivate::SeekDataCb(
    GstAppSrc *src G_GNUC_UNUSED, guint64 offset, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;

    if (priv->seekData) {
        priv->seekData(offset);
        return TRUE;
    }

    return FALSE;
}

void MediaPlayerPrivate::SourceSetup(GstElement *pipeline G_GNUC_UNUSED,
    GstElement *source, gpointer user_data) {
    auto priv = (MediaPlayerPrivate *)user_data;
    GstAppSrcCallbacks appSrcCbs;

    if (!priv->set_source_buffer_)
        return;

    /* Configure appsrc with caps */
    if (priv->appsrc_)
        gst_object_unref(priv->appsrc_);
    priv->appsrc_ = GST_APP_SRC(gst_object_ref(source));

    if (priv->caps_) {
        gst_app_src_set_caps(priv->appsrc_, priv->caps_);
        gst_caps_unref(priv->caps_);
    }

    /* Set up Callbacks */
    appSrcCbs.need_data = NeedDataCb;
    if (priv->seekData) {
        appSrcCbs.seek_data = SeekDataCb;
        g_object_set(G_OBJECT(priv->appsrc_), "stream-type",
            GST_APP_STREAM_TYPE_SEEKABLE, NULL);
    }
    if (priv->enoughData) {
        appSrcCbs.enough_data = EnoughDataCb;
    }

    if (priv->is_raw_format_)
        g_object_set(G_OBJECT(priv->appsrc_), "format", GST_FORMAT_TIME, NULL);
    else
        g_object_set(G_OBJECT(priv->appsrc_), "format", GST_FORMAT_BYTES, NULL);

    gst_app_src_set_callbacks(priv->appsrc_, &appSrcCbs, priv, NULL);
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
    return stream_type_;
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

bool MediaPlayerPrivate::PlayPauseCb() {
    if (onPlayPause) {
        onPlayPause();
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

void MediaPlayerPrivate::PadAdded(GstElement *dec, GstPad *pad, gpointer data) {
    auto priv = (MediaPlayerPrivate *)data;
    GST_DEBUG_OBJECT (priv->pipeline_, "Entry of padadded callback\n");
    GstCaps *caps = NULL;
    GstPad *sinkpad = NULL;

    priv->SetHigherSampleRate(false);

    caps = gst_pad_get_current_caps(pad);
    gchar *caps_str = gst_caps_to_string(caps);
    ADK_LOG_INFO(LOGTAG " %s: %s -- %s pad of %s Caps: %s",
        __func__,
        priv->app_name_.c_str(),
        GST_PAD_NAME(pad),
        GST_ELEMENT_NAME(GST_PAD_PARENT(pad)),
        caps_str);
    g_free(caps_str);
    if (caps) {
        const GstStructure *s = NULL;
        const GValue *val = NULL;
        guint64 channel_mask = 0;
        int channels = 0;

        s = gst_caps_get_structure(caps, 0);

        val = gst_structure_get_value(s, "channels");
        if (val) {
            channels = g_value_get_int(val);
            priv->channel_count_ = channels;
        }
        val = gst_structure_get_value(s, "rate");
        if (val) {
            priv->sample_rate_ = g_value_get_int(val);
            if (priv->sample_rate_ > MAXRATE)
                priv->SetHigherSampleRate(true);
        }

        val = gst_structure_get_value(s, "format");
        if (val) {
            priv->format_ = g_value_get_string(val);
        }

        val = gst_structure_get_value(s, "channel-mask");
        if (val) {
            channel_mask = gst_value_get_bitmask(val);
            priv->channel_mask_ = channel_mask;
        }
        gst_caps_unref(caps);
    }


    if(priv->stream_type_ == MediaPlayer::StreamType::Music){
#ifdef BASEMACHINE_qcs40x
#ifdef MELOD_DOLBY_PP_PLUGINS
        ADK_LOG_DEBUG(LOGTAG " %s:%d Stream type is MUSIC %d and player is %s\n", __func__,
            __LINE__ , priv->stream_type_, priv->app_name_.c_str());
        if (priv->plugin_vector_.size() > 0) {
            ADK_LOG_INFO(LOGTAG " Post processing is enabled\n");
            sinkpad = gst_element_get_static_pad(priv->plugin_vector_.front(), "sink");
        }
        if (priv->melod_postproc_bin_) {
            ADK_LOG_DEBUG(LOGTAG " %s:%d MelodBin is not NULL\n",__func__, __LINE__);
            priv->MelodLink();
            if (!sinkpad){
                ADK_LOG_INFO(LOGTAG " Melod Post processing is enabled\n");
                sinkpad = gst_element_get_static_pad(priv->melod_postproc_bin_, "sink");
            }
        } else {
            // for allplay slave players
            ADK_LOG_INFO(LOGTAG " No Post processing is enabled\n");
            sinkpad = gst_element_get_static_pad(priv->pulsesink_, "sink");
        }
#endif
#endif
    } else {
        double gst_vol2;
        ADK_LOG_DEBUG(LOGTAG " %s:%d MelodBin is NULL\n",__func__, __LINE__);
        ADK_LOG_DEBUG(LOGTAG " %s:%d Stream type is non-MUSIC %d and player is %s\n", __func__,
            __LINE__ , priv->stream_type_, priv->app_name_.c_str());
        g_object_get(G_OBJECT(priv->volume_plugin_), "volume", &gst_vol2, NULL);
        ADK_LOG_DEBUG(LOGTAG " The volume set now is %f\n", gst_vol2);
        sinkpad = gst_element_get_static_pad(priv->volume_plugin_, "sink");
    }
    GstPadLinkReturn link_ret = gst_pad_link(pad, sinkpad);
    if (link_ret != GST_PAD_LINK_OK) {
        ADK_LOG_ERROR(LOGTAG "%s :: Line %d, gst_pad_link failed -- (%d):%s",
            __func__, __LINE__, link_ret, gst_pad_link_get_name (link_ret));
        ADK_LOG_ERROR(LOGTAG " %s: %s pad of %s --> %s pad of %s  failed...", __func__,
            GST_PAD_NAME(pad), GST_ELEMENT_NAME(GST_PAD_PARENT(pad)),
            GST_PAD_NAME(sinkpad), GST_ELEMENT_NAME(GST_PAD_PARENT(sinkpad)));
    } else {
        ADK_LOG_INFO(LOGTAG " %s: %s pad of %s --> %s pad of %s  success...", __func__,
            GST_PAD_NAME(pad), GST_ELEMENT_NAME(GST_PAD_PARENT(pad)),
            GST_PAD_NAME(sinkpad), GST_ELEMENT_NAME(GST_PAD_PARENT(sinkpad)));
    }
    GST_DEBUG_OBJECT (priv->pipeline_,"End of padadded callback\n");
    gst_object_unref(sinkpad);
}

bool MediaPlayerPrivate::Init(std::string name, MediaPlayer::StreamType type,
    MediaPlayer::Flags flags, MediaPlayer::Properties props) {
    ADK_LOG_INFO(LOGTAG " %s: Player name:%s flags:0x%04x", __func__, name.c_str(), flags);
    player_flags_ = flags;
    ADK_LOG_INFO(LOGTAG "player flags are %d\n", player_flags_);
    // Read value of compressed offload flag from database.
    GstPad *pad;
    if (config_) {
        config_->Read(
            &compressed_offload_flag_, "mediaplayer.compressed_offload");
        config_->Read(
            &melod_stereo_virtualization_, "mediaplayer.melod_stereo_virtualization");
        ReadDRCreferenceLevelfromDB();
    }
    if (type != MediaPlayer::StreamType::ControlOnly) {
        // Technically this needs to be called just once, but repeated calls
        // will have no effect
        if (!gst_init_check(0, NULL, NULL)) {
            ADK_LOG_ERROR(LOGTAG "Failed to initialise gstreamer framework");
            return false;
        }
        GST_DEBUG_CATEGORY_INIT(
            mediaplayerlib_debug, "adk-mpl", 0, "adk-mpl");
        pipeline_ = GST_PIPELINE(gst_pipeline_new(name.c_str()));
        if (flags & MediaPlayer::Flags::Timestamp) {
            // Use pulsedirectsink, which supports timestamping
            pulsesink_ =
                gst_element_factory_make("pulsedirectsink", "audiosink");
            // With timestamps rendering, we do not need to delay the playback
            // to ensure glitch free playback since the timestamps will do it
            // already. And we do not even want to delay sending the packets
            // either or the audio could arrive too late.
            // Similarly, there is no need for prebuffering (but we do want it
            // to be non-zero to allow auto-uncorking of the stream).
            // And minreq doesn't matter since we work with whole packets.
            g_object_set(pulsesink_, "timestamp", TRUE, "tlength", 1, "minreq",
                1, "prebuf", 1, NULL);

            // Add probe to PA sink to compute the latency
            SetupDelayProbe(pulsesink_);

        } else if (compressed_offload_flag_
            && (type == MediaPlayer::StreamType::Music)) {
            pulsesink_ =
                gst_element_factory_make("pulsedirectsink", "audiosink");
            g_object_set(pulsesink_, "device", SINKOFFLOAD0, NULL);
        } else if (compressed_offload_flag_
            && (type != MediaPlayer::StreamType::Music)){
            pulsesink_ = gst_element_factory_make("pulsesink", "audiosink");
            g_object_set(pulsesink_, "device", "offload1", NULL);
        }
        else {
            // Use standard pulsedirectsink for other cases
            pulsesink_ = gst_element_factory_make("pulsedirectsink", "audiosink");

            g_object_set(G_OBJECT(pulsesink_), "timestamp", FALSE, NULL);

            if (compressed_offload_flag_
                || type != MediaPlayer::StreamType::Music)
                g_object_set(pulsesink_, "device", "offload1", NULL);
        }

        auto *st = gst_structure_new("property", "media.role", G_TYPE_STRING,
            EnumToString(type), "qti.adk.mediaplayerlib.name", G_TYPE_STRING,
            name.c_str(), NULL);

        for (auto prop : props) {
            gst_structure_set(st, prop.first.c_str(), G_TYPE_STRING,
                prop.second.c_str(), NULL);
        }

        g_object_set(pulsesink_, "stream-properties", st, NULL);
        gst_structure_free(st);

#ifdef BASEMACHINE_qcs40x
#ifdef MELOD_DOLBY_PP_PLUGINS
        /* Create melod post proc bin
        (audioconvert->drc->audioconvert->matrix->
            around->audioconvert->bassmanagement)
        DRC is always required for live source path for volume control
        */
        ADK_LOG_DEBUG(LOGTAG " %s:%d Stream type is %d and player is %s\n", __func__,
            __LINE__, type, name.c_str());
        if (type == MediaPlayer::StreamType::Music) {
            CreateMelodPostprocBin();
        }
        if((name.compare("AllPlaySlave")) == 0){
           ADK_LOG_INFO(LOGTAG " AllplaySlave player and Stream type is %d\n", type);
           g_object_unref(melod_postproc_bin_);
           melod_postproc_bin_ = NULL;
           PluginNameToElement[adk::mediaplayerlib::kMelodBin] = NULL;
        }
#endif
#endif
        if (flags & MediaPlayer::Flags::EnableLiveSource) {
            is_live_src_ = true;
            delay_fields.src_delay = 10000; //TODO define a macro for this
            ADK_LOG_INFO(LOGTAG "LiveSource flag is enabled");
            /* All required plugins for live use cases are create at init time */
            if (InitElements() < 0) {
                ADK_LOG_INFO(LOGTAG "%s:Init Elements failed", __func__);
                return false;
            }
            if(!(flags & MediaPlayer::Flags::DisableDecoder)){
                ADK_LOG_INFO(LOGTAG " %s:%d Dolby is not disabled\n", __func__, __LINE__);
                /* Create decoder-bin and different decoder elements */
                if (CreateDecoders() < 0) {
                    ADK_LOG_INFO(LOGTAG "%s:Decoder elments creation failed", __func__);
                    return false;
                } else {
                    InitDecPropMatchTables();
                }
            } else {
                ADK_LOG_INFO(LOGTAG " %s:%d Dolby is disabled for BT\n", __func__, __LINE__);
            }

            /* Register callbacks for PCM and Dolby stream detect parser */
            SetCallbacks();
        } else {
            if (compressed_offload_flag_) {
                ADK_LOG_INFO(LOGTAG
                    "Compressed-offload flag is enabled"
                    "playbin will be created");
                gint playbin_flags;
                // Creating pipeline with playbin as compressed-offload is enabled
                pipeline_ = GST_PIPELINE(gst_element_factory_make(
                    "playbin", "player"));

                if (flags & MediaPlayer::Flags::EnableBuffering) {
                    g_object_get(pipeline_, "flags", &playbin_flags, NULL);
                    // Set GST_PLAY_FLAG_BUFFERING
                    g_object_set(pipeline_, "flags", playbin_flags | (1 << 8), NULL);
                }

                g_signal_connect(pipeline_, "source-setup",
                    G_CALLBACK(MediaPlayerPrivate::SourceSetup), this);
                g_signal_connect(pipeline_, "element-setup",
                    G_CALLBACK(MediaPlayerPrivate::ElementSetupCb), this);
                g_object_set(pipeline_, "audio-sink", pulsesink_, NULL);

            } else {
                ADK_LOG_INFO(LOGTAG
                    " Compressed-offload flag is disabled "
                    "uridecodebin will be created");

                // Creating pipeline with uridecodebin
                uridecodebin_ = gst_element_factory_make("uridecodebin", "player");

                if (flags & MediaPlayer::Flags::EnableBuffering) {
                    // Set GST_PLAY_FLAG_BUFFERING
                    g_object_set(uridecodebin_, "use-buffering", 1 << 8, NULL);
                }

                g_signal_connect(uridecodebin_, "source-setup",
                    G_CALLBACK(MediaPlayerPrivate::SourceSetup), this);

                if (!gst_bin_add(GST_BIN(pipeline_), uridecodebin_)) {
                    ADK_LOG_ERROR(LOGTAG " Uridecodebin is not added to pipeline\n");
                    return false;
                } else {
                    ADK_LOG_ERROR(LOGTAG " Uridecodebin is added to pipeline\n");
                }

                if (!gst_bin_add(GST_BIN(pipeline_), pulsesink_)) {
                    ADK_LOG_ERROR(LOGTAG " pulsedirectsink is not added to pipeline\n");
                    return false;
                } else {
                    ADK_LOG_ERROR(LOGTAG " pulsedirectsink is added to pipeline\n");
                }
#ifdef BASEMACHINE_qcs40x
#ifdef MELOD_DOLBY_PP_PLUGINS
                if (melod_postproc_bin_) {
                    ADK_LOG_DEBUG(LOGTAG " %s:%d MelodBin is not NULL\n",__func__, __LINE__);
                    if (!gst_bin_add(GST_BIN(pipeline_), melod_postproc_bin_)) {
                        ADK_LOG_ERROR(LOGTAG " melod_postproc_bin is not added to pipeline\n");
                        return false;
                    } else {
                        ADK_LOG_DEBUG(LOGTAG " melod_postproc_bin is added to pipeline\n");
                    }
                    GstPad *melodsrcpad = gst_element_get_static_pad(melod_postproc_bin_, "src");
                    GstPad *sinkpad = gst_element_get_static_pad(pulsesink_, "sink");

                    if(gst_pad_link(melodsrcpad, sinkpad) != GST_PAD_LINK_OK) {
                        ADK_LOG_ERROR(LOGTAG " linking melod_postproc_bin to pulsedirectsink failed\n");
                        gst_bin_remove(GST_BIN(pipeline_), melod_postproc_bin_);
                        g_object_unref(melod_postproc_bin_);
                        melod_postproc_bin_ = NULL;
                    } else {
                        ADK_LOG_INFO(LOGTAG " linked melod_postproc_bin to pulsedirectsink\n");
                        is_melod_bm_present_ = false;
                    }
                    gst_object_unref(melodsrcpad);
                    gst_object_unref(sinkpad);
                }
#endif
#endif
                if (type != MediaPlayer::StreamType::Music) {
                    ADK_LOG_DEBUG(LOGTAG " %s:%d Stream type is non-MUSIC\n", __func__, __LINE__);
                    if(!HandleNonMusicStreamVolume(name)){
                        ADK_LOG_ERROR(LOGTAG " Volume handling in non-Music stream is failed\n");
                    }
                }
                g_signal_connect(uridecodebin_, "pad-added", G_CALLBACK(PadAdded), this);
                if (melod_postproc_bin_){
                    pad = gst_element_get_static_pad(pulsesink_, "sink");
                    gst_pad_add_probe(pad,
                        (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM|GST_PAD_PROBE_TYPE_EVENT_FLUSH),
                        MelodFlushProbeCallback, this, NULL);
                    gst_object_unref(pad);
                }
            }
        }
    }
    stream_type_ = type;
    app_name_ = name;

    thread_main_context_ = g_main_context_new();
    main_loop_ = g_main_loop_new(thread_main_context_, FALSE);

    lock_ = std::unique_lock<std::mutex>(mutex_);

    // Start up a thread for receiving callbacks from the pipeline's bus
    thread_running_ = false;
    thread_ = std::thread(MediaPlayerPrivate::MainloopThread, this);

    // Wait until the thread is actually created
    cond_.wait(lock_, [this] { return thread_running_; });

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    if (DBusInit() < 0) {
        ADK_LOG_ERROR("%s, " LOGTAG "DBusInit failed\n", app_name_.c_str());
        return false;
#endif
    } else {
        ADK_LOG_INFO("%s, " LOGTAG "DBusInit successfull\n", app_name_.c_str());
        uint64_t total_delay = GetTotalDelay();
        ADK_LOG_DEBUG(LOGTAG " Delay reported by Pipeline+Source: %" PRIu64, total_delay);
        uint64_t ttp_offset = ComputeTTPOffset(total_delay, true);
        ADK_LOG_DEBUG(LOGTAG " Final TTP offset: %" PRIu64, ttp_offset);
    }
    InitGlobalSetting();

    //TODO : The below call is not needed if InitPPElementWithSystemValue is called after
    //       factory making post processing elements appropriately. the below is added as by the
    //       time InitPPElementWithSystemValue is called, dbus connection was not yet established.
#ifdef MELOD_DOLBY_PP_PLUGINS
    if (type != MediaPlayer::StreamType::ControlOnly) {
            if (IsAudioManagerAvailable()) {
                InitPPsWithSystemValue();
            }
    }
#endif
#ifdef DUALMONO_ENABLED
    /* This mutex is used to wait for the condition signal used by "cond"
     * condition variable */
    g_mutex_init (&(dual_mono_info_.mutex));
    /* This mutex is used to handle the callbacks of the deinterleave element:
     * pad-added and no-more-pads sequentially. */
    g_mutex_init (&(dual_mono_info_.mutex_de_interleave));
    /* This condition variale is used for signalling when the required task
     * is completed. Dropping the EOS, all pads being created by deinterleave */
    g_cond_init (&(dual_mono_info_.cond));
    dual_mono_info_.is_current_stream_dual_mono = FALSE;
    dual_mono_info_.dual_mono_channel_config_ = DUAL_MONO_PLAY_STEREO;
#endif /* DUALMONO_ENABLED */

    if (stream_type_ == MediaPlayer::StreamType::ControlOnly) {
        return true;
    } else {
        if (pipeline_)
            return true;
        else
            return false;
    }
}

bool MediaPlayerPrivate::HandleNonMusicStreamVolume(std::string name){
    ADK_LOG_DEBUG(LOGTAG " %s:%d Stream type is non-MUSIC type %s\n", __func__, __LINE__, name.c_str());
    volume_plugin_ = gst_element_factory_make("volume", "volume_plugin");
    if (config_) {
        config_->Read(
            &avs_speech_volume_, "mediaplayer.avs_speech_volume");
    }
    g_print("The value of AVS speech volume is %f\n", avs_speech_volume_);
    g_object_set(G_OBJECT(volume_plugin_), "volume", avs_speech_volume_, NULL);
    if (!gst_bin_add(GST_BIN(pipeline_), volume_plugin_)) {
        ADK_LOG_ERROR(LOGTAG " volume_plugin is not added to pipeline\n");
        return false;
    } else {
        ADK_LOG_DEBUG(LOGTAG " volume_plugin is added to pipeline\n");
    }
    if (!gst_element_link(volume_plugin_, pulsesink_)) {
        ADK_LOG_ERROR(LOGTAG " Could not link volume_plugin to sink\n");
        return false;
    } else {
        ADK_LOG_INFO(LOGTAG "linked volume_plugin to sink\n");
    }
    return true;
}

void MediaPlayerPrivate::ReadDRCreferenceLevelfromDB(){
    int value_int;
    if(config_ && config_->Read(
        &value_int, adk::mediaplayerlib::kDolbyDrcReferenceLevel)){
        dolby_drc_reference_level_ = static_cast<int16_t>(value_int);
        ADK_LOG_INFO(LOGTAG "DRC reference level for dolby stream is %d", dolby_drc_reference_level_);
    } else {
        ADK_LOG_ERROR(LOGTAG "Unable to read DRC reference level for dolby stream\n");
        dolby_drc_reference_level_ = -25; //tuned value for dolby extended graph volume normalization
    }
    if(config_ && config_->Read(
        &value_int, adk::mediaplayerlib::kDtsDrcReferenceLevel)){
        dts_drc_reference_level_ = static_cast<int16_t>(value_int);
        ADK_LOG_INFO(LOGTAG "DRC reference level for dts stream is %d", dts_drc_reference_level_);
    } else {
        ADK_LOG_ERROR(LOGTAG "Unable to read DRC reference level for DTS stream\n");
        dts_drc_reference_level_ = -30; //tuned value for DTS stream volume normalization
    }
    if(config_ && config_->Read(
        &value_int, adk::mediaplayerlib::kPcmDrcReferenceLevel)){
        pcm_drc_reference_level_ = static_cast<int16_t>(value_int);
        ADK_LOG_INFO(LOGTAG "DRC reference level for PCM stream is %d", pcm_drc_reference_level_);
    } else {
        ADK_LOG_ERROR(LOGTAG "Unable to read DRC reference level for PCM stream\n");
        pcm_drc_reference_level_ = -35; //tuned value for PCM stream volume normalization
    }
}

void MediaPlayerPrivate::SetPreferredSinkLatencyInMilliSeconds(
    std::chrono::milliseconds latency) {
    /* Convert milliseconds to microseconds as buffer-time in pulsesink expects
     * it to be in microseconds */
    gint64 latency_time = (gint64)(latency.count() * GST_USECOND);
    if (pulsesink_ && !compressed_offload_flag_ && stream_type_ != MediaPlayer::StreamType::Music) {
        g_object_set(G_OBJECT(pulsesink_), "buffer-time", latency_time,
            "latency-time", (gint64)10000, NULL);
    }
}
gint MediaPlayerPrivate::GetChannelPositionFromString(gchar *str) {
    int i, position = GST_AUDIO_CHANNEL_POSITION_INVALID;

    for (i = 0; i < PA_MAX_CHANNEL_POSITION; i++) {
        if (!g_strcmp0(str, pa_gst_ch_pos_table[i].pa_pos_name)) {
            position = pa_gst_ch_pos_table[i].gst_pos;
            break;
        }
    }
    return position;
}

guint64 MediaPlayerPrivate::GetChannelMaskFromChannelMap(guint8 channels,
    std::vector<std::string> channel_map) {
    GstAudioChannelPosition gst_channel_positions[channels];
    guint8 channel_index = 0;
    guint64 channel_mask = 0;

    for (auto i = 0; i < channel_map.size(); i++) {
        gst_channel_positions[channel_index++] =
            (GstAudioChannelPosition)GetChannelPositionFromString((gchar *)channel_map.at(i).c_str());
    }

    if (channel_index >= channels && !gst_audio_channel_positions_to_mask(gst_channel_positions, channels, false, &channel_mask)) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Failed to get channel mask from positions");
        ADK_LOG_INFO(LOGTAG "Failed to get channel mask from positions");
    }
    std::cout << "channel mask before returning= " << channel_mask << std::endl;
    return channel_mask;
}

std::string MediaPlayerPrivate::get_prop_from_list(std::string prop_list, std::string key) {
    std::size_t key_start, key_end, val_start, val_end;
    std::string val;
    key_start = prop_list.find(key);
    if (key_start == std::string::npos) {
        return std::string();
    }
    key_end = prop_list.find_first_of(" =", key_start);
    val_start = prop_list.find_first_not_of(" =\\\"", key_end);
    if (val_start == std::string::npos) {
        return std::string();
    }
    val_end = prop_list.find_first_of("\\\"", val_start);
    val = prop_list.substr(val_start, val_end - val_start);
    return val;
}

void MediaPlayerPrivate::get_dsd_props_from_proplist (std::vector<format_info_t> supported_formats_, dsd_prop_t *dsd_prop) {
    std::vector<format_info_t>::iterator it;
    std::string val;

    for (it = supported_formats_.begin(); it < supported_formats_.end(); it++)  {
        val = get_prop_from_list(it->format_proplist_, "format.rate");
        if (!val.empty())
            dsd_prop->capture_frequency = atoi(val.c_str());
        val = get_prop_from_list(it->format_proplist_, "format.channels");
        if (!val.empty())
            dsd_prop->capture_channels = atoi(val.c_str());
        val = get_prop_from_list(it->format_proplist_, "format.sample_format");
        if (!val.empty())
            g_snprintf(dsd_prop->capture_format, 16, "%s", val.c_str());
        val = get_prop_from_list(it->format_proplist_, "dsd-actual-channel-count");
        if (!val.empty())
            dsd_prop->channels = atoi(val.c_str());
        val = get_prop_from_list(it->format_proplist_, "dsd-type");
        if (!val.empty())
            dsd_prop->dsd_type = atoi(val.c_str());
        val = get_prop_from_list(it->format_proplist_, "dsd-actual-channel-map");
        if (!val.empty()) {
            guint8 j = 0;
            gchar **channels;
            channels = g_strsplit(val.c_str(),",",-1);
            ADK_LOG_INFO("channel positions:\n");
            while (channels[j] != NULL) {
                dsd_prop->channel_map.push_back(channels[j]);
                ADK_LOG_INFO("%s\n", channels[j]);
                j++;
            }
            g_strfreev(channels);
        }
        val = get_prop_from_list(it->format_proplist_, "actual-encoding");
        if (!val.empty())
            g_snprintf(dsd_prop->encoding, 16, "%s", val.c_str());
    }
    ADK_LOG_INFO("Properties obtained from proplist : capture-frequency=%d, capture-channels=%d,capture-format=%s\n",dsd_prop->capture_frequency,dsd_prop->capture_channels,dsd_prop->capture_format);
    ADK_LOG_INFO("Properties obtained from proplist : dsd-actual-channel-count=%d,dsd-type=%d,actual-encoding=%s\n",dsd_prop->channels,dsd_prop->dsd_type,dsd_prop->encoding);
}

GstCaps *MediaPlayerPrivate::GetGstCaps(PASourceDeviceInfo_t info) {
    GstCaps *caps;
    gchar *encoding_format = (gchar *)info.supported_formats_.at(0).encoding_format_.c_str();
    std::string format;
    const gchar *format_ucase;
    gint width;
    gboolean is_4x = false;
    const GstAudioFormatInfo *fmt_info;

    params_.sampling_rate = info.sample_spec_.rate_;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, " sample rate: %d ", params_.sampling_rate);
    ADK_LOG_INFO(LOGTAG "sample rate: %d", params_.sampling_rate);
    params_.channels = info.sample_spec_.channels_;
    sample_rate_ = params_.sampling_rate;
    channel_count_ = info.sample_spec_.channels_;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, " Channels: %d ", params_.channels);
    ADK_LOG_INFO(LOGTAG "Channels: %d", params_.channels);
    guint64 channel_mask = GetChannelMaskFromChannelMap(params_.channels,
        info.channel_map_);
    channel_mask_ = channel_mask;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "channel mask %0x", channel_mask);
    ADK_LOG_INFO(LOGTAG "channel mask %0x", channel_mask);

    blocksize_ = info.buffer_size_;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, " Blocksize: %d ", blocksize_);
    ADK_LOG_INFO(LOGTAG " Blocksize: %d", blocksize_);

    format = info.sample_spec_.format_;
    // format_ = format.c_str();
    format_ucase = g_ascii_strup(format.c_str(), format.length());
    std::unique_ptr<const gchar, gcharFree> format_ucase_ptr {format_ucase};
    ADK_LOG_INFO(LOGTAG " Format from sample is: %s\n", format.c_str());
    ADK_LOG_INFO(LOGTAG " Format after conversion: %s\n", format_ucase);
    source_format_ = format_ucase;
    is_pcm_content_ = false;

    // Calculating capture interval for pulsedirectsrc
    fmt_info = gst_audio_format_get_info(gst_audio_format_from_string(format_ucase));
    width = GST_AUDIO_FORMAT_INFO_WIDTH(fmt_info);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, " Bitdepth : %d", width);
    ADK_LOG_INFO(LOGTAG " Bitdepth : %d\n", width);

    if (!g_strcmp0(encoding_format, "unknown-iec61937")) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " Its unknown-iec61937 !!!");
        encoding_format = "audio/x-iec61937";
        caps = gst_caps_new_simple(encoding_format,
            "format", G_TYPE_STRING, format_ucase,
            "payload-type", G_TYPE_STRING, "normal",
            "rate", G_TYPE_INT, params_.sampling_rate,
            "channels", G_TYPE_INT, params_.channels, NULL);
    } else if (!g_strcmp0(encoding_format, "unknown-4x-iec61937")) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " Its unknown-4x-iec61937 !!!");
        encoding_format = "audio/x-iec61937";
        is_4x = TRUE;
        params_.sampling_rate = params_.sampling_rate / 4;
        caps = gst_caps_new_simple(encoding_format,
            "format", G_TYPE_STRING, format_ucase,
            "payload-type", G_TYPE_STRING, "4x",
            "rate", G_TYPE_INT, params_.sampling_rate,
            "channels", G_TYPE_INT, params_.channels, NULL);

    } else if (!g_strcmp0(encoding_format, "unknown-hbr-iec61937")) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " Its unknown-hbr-iec61937 !!!");
        encoding_format = "audio/x-iec61937";
        caps = gst_caps_new_simple(encoding_format,
            "format", G_TYPE_STRING, format_ucase,
            "payload-type", G_TYPE_STRING, "hbr",
            "rate", G_TYPE_INT, params_.sampling_rate,
            "channels", G_TYPE_INT, params_.channels, NULL);
    } else if (!g_strcmp0(encoding_format, "dsd")) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " Its DSD.... not handling for now !!!");
        //TBD dsd caps formation for ttp usecase
    } else if (!g_strcmp0(encoding_format, "pcm")) {

        if (info.supported_formats_.size() > 1
            && info.supported_formats_.at(1).format_proplist_.find("dsd") != std::string::npos) {

            dsd_prop_t dsd_prop;
            get_dsd_props_from_proplist(info.supported_formats_, &dsd_prop);
            channel_mask = GetChannelMaskFromChannelMap(dsd_prop.channels, dsd_prop.channel_map);
            ADK_LOG_INFO(LOGTAG "New channel mask for DSD 0x%x", channel_mask);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, " Its PCM !!! enumerating as DSD !!!");
            ADK_LOG_INFO(LOGTAG " checking DSD path");
            if (chosen_dsd_path_ != dsd_path_) {
                dsd_path_ = chosen_dsd_path_;
                ADK_LOG_INFO(LOGTAG " %s: DSD path set to %d (%s)", __func__, dsd_path_, (dsd_path_ == 0)? "Native" : "Non-Native");
            }
            if (dsd_path_ == DSD_PATH_NON_NATIVE) {
                ADK_LOG_INFO(LOGTAG " filling caps for the non-native DSD path");
                encoding_format = "audio/x-dsd";
                caps = gst_caps_new_simple(encoding_format,
                    "rate", G_TYPE_INT, (dsd_prop.dsd_type * dsd_prop.capture_frequency / 8),
                    "format", G_TYPE_STRING, "U8",
                    "channels", G_TYPE_INT, dsd_prop.channels,
                    "lsbf", G_TYPE_BOOLEAN, false,
                    "planar", G_TYPE_BOOLEAN, true,
                    "dsd-type", G_TYPE_INT, dsd_prop.dsd_type,
                    "non-native", G_TYPE_BOOLEAN, true,
                    "capture-frequency", G_TYPE_INT, dsd_prop.capture_frequency,
                    "capture-channels", G_TYPE_INT, dsd_prop.capture_channels,
                    "capture-format", G_TYPE_STRING, dsd_prop.capture_format,
                    NULL);
            } else if (dsd_path_ == DSD_PATH_NATIVE) {
                ADK_LOG_INFO(LOGTAG " filling caps for native DSD path");
                encoding_format = "audio/x-dsd";
                caps = gst_caps_new_simple(encoding_format,
                    "rate", G_TYPE_INT, dsd_prop.capture_frequency,
                    "channels", G_TYPE_INT, dsd_prop.channels,
                    "dsd-type", G_TYPE_INT, dsd_prop.dsd_type,
                    "non-native", G_TYPE_BOOLEAN, false,
                    "capture-frequency", G_TYPE_INT, dsd_prop.capture_frequency,
                    "capture-channels", G_TYPE_INT, dsd_prop.capture_channels,
                    "capture-format", G_TYPE_STRING, dsd_prop.capture_format,
                    NULL);
            } else {
                ADK_LOG_ERROR(LOGTAG " incorrect DSD path");
                return NULL;
            }
        } else {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, " Its PCM !!!");
            encoding_format = "audio/x-raw";
            is_pcm_content_ = true;
            caps = gst_caps_new_simple(encoding_format,
               "rate", G_TYPE_INT, params_.sampling_rate,
               "channels", G_TYPE_INT, params_.channels,
               "format", G_TYPE_STRING, format_ucase, NULL);
        }


    } else {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " Bad Source Format !!!");
    }

    /* adding channel-mask and layout to the caps */
    gst_caps_set_simple(caps, "channel-mask", GST_TYPE_BITMASK, channel_mask, NULL);
    gst_caps_set_simple(caps, "layout", G_TYPE_STRING, "interleaved", NULL);

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "encoding_format is :%s", encoding_format);
    ADK_LOG_INFO(LOGTAG "encoding_format is :%s", encoding_format);

    if (is_ttp_enabled_) {
        // Calculating capture interval for pulsedirectsrc
        if (is_4x)
            capture_interval_ =
                (((guint64)(blocksize_ / ((width / 8) * params_.channels))
                     * GST_MSECOND)
                    / (params_.sampling_rate * 4));
        else
            capture_interval_ =
                (((guint64)(blocksize_ / ((width / 8) * params_.channels))
                     * GST_MSECOND)
                    / params_.sampling_rate);
    }

    ADK_LOG_INFO(LOGTAG "Blocksize :%d\n", blocksize_);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Blocksize :%d\n", blocksize_);
    ADK_LOG_INFO(LOGTAG
        "Capture interval while setting is %" PRIu64 "\n",
        capture_interval_);
    GST_CAT_DEBUG(GST_CAT_DEFAULT,
        "Capture interval is %" PRIu64 "\n",
        capture_interval_);
    gchar *caps_str = gst_caps_to_string(caps);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "caps :%s", caps_str);
    ADK_LOG_INFO(LOGTAG "caps :%s", caps_str);
    g_free(caps_str);

    return caps;
}

int MediaPlayerPrivate::CreateSourceBin(setup_info_t info) {
    GstCaps *caps;
    guint i, size;

    ADK_LOG_INFO(LOGTAG "%s:Set device name to source and caps to capsfilter", __func__);
    cur_device_name_ = (gchar *)info.device_info.name_.c_str();
    caps = GetGstCaps(info.device_info);

    if (caps != NULL)
        size = gst_caps_get_size(caps);
    else {
        ADK_LOG_ERROR(LOGTAG "%s:%d, Caps is NULL", __func__, __LINE__);
        return -1;
    }

    for (i = 0; i < size; ++i) {
        GstStructure *s = gst_caps_get_structure(caps, i);
        if (gst_structure_has_name(s, "audio/x-raw")) {
            is_stream_pcm_ = true;
            is_stream_dsd_ = false;
        } else if (gst_structure_has_name(s, "audio/x-dsd")) {
            is_stream_dsd_ = true;
            is_stream_pcm_ = false;
            gst_structure_get_int(s, "rate", &(dsd_props_.sample_rate));
            gst_structure_get_int(s, "channels", &(dsd_props_.channels));
            gst_structure_get_int(s, "dsd-type", &(dsd_props_.dsd_type));
        } else {
            // else the stream type will be encoded
            is_stream_pcm_ = false;
            is_stream_dsd_ = false;
        }
    }

    ADK_LOG_INFO(LOGTAG "Current device name:%s", cur_device_name_);
    gchar *caps_str = gst_caps_to_string(caps);
    ADK_LOG_INFO(LOGTAG "Caps:%s", caps_str);
    g_free(caps_str);

    if (is_ttp_enabled_) {
        ADK_LOG_INFO(LOGTAG "Blocksize while setting is: %d", blocksize_);
        ADK_LOG_INFO(LOGTAG
            "Capture interval while setting is %" PRIu64 "\n",
            capture_interval_);
        g_object_set(G_OBJECT(pulsedirectsrc_), "blocksize", blocksize_, NULL);
        g_object_set(G_OBJECT(pulsedirectsrc_), "capture-interval", capture_interval_, NULL);
    }

    /* Set caps */
    g_object_set(G_OBJECT(livesrc_parsers_.capsfilter), "caps", caps, NULL);
    // if (dsd_path_ == DSD_PATH_NON_NATIVE) {
    //     /* Get the updated caps and set it to capsfilter */
    //     caps = SetDSDNonNativeCaps(caps);
    //     g_object_set(G_OBJECT(livesrc_parsers_.capsfilter), "caps", caps, NULL);
    // }

    if (is_stream_dsd_ || is_ttp_enabled_) {
        ADK_LOG_INFO(LOGTAG "setting device name to pulsedirectsrc");
        g_object_set(G_OBJECT(pulsedirectsrc_), "device", cur_device_name_, NULL);

        GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, pulsedirectsrc_);
        ADK_LOG_INFO(LOGTAG "adding pulsedirectsrc to pipeline");
        if (!gst_bin_add(GST_BIN(pipeline_), pulsedirectsrc_)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add pulsedirectsrc to pipeline\n");
            ADK_LOG_ERROR(LOGTAG "couldn't add pulsedirectsrc to pipeline\n");
            return -1;
        }
        bin_ele_stacks_.pipeline_stack.push(pulsedirectsrc_);

        GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT,
            livesrc_parsers_.capsfilter);
        ADK_LOG_INFO(LOGTAG " adding capsfilter to pipeline");
        if (!gst_bin_add(GST_BIN(pipeline_), livesrc_parsers_.capsfilter)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add capsfilter to pipeline\n");
            ADK_LOG_ERROR(LOGTAG "couldn't add capsfilter to pipeline\n");
            return -1;
        }
        bin_ele_stacks_.pipeline_stack.push(livesrc_parsers_.capsfilter);

        GST_DEBUG_OBJECT(pipeline_, "linking..pulsedirectsrc->capsfilter");
        ADK_LOG_INFO(LOGTAG "linking..pulsedirectsrc->capsfilter");
        if (!gst_element_link(pulsedirectsrc_, livesrc_parsers_.capsfilter)) {
            ADK_LOG_ERROR(LOGTAG "%s:%d, Could not link pulsedirectsrc->capsfilter",
                __func__, __LINE__);
            g_printerr("Could not link pulsedirectsrc->capsfilter\n");
            return -1;
        }
    } else {
        ADK_LOG_INFO(LOGTAG "setting device name to pulsesrc");
        g_object_set(G_OBJECT(pulsesrc_), "device", cur_device_name_, NULL);

        GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, pulsesrc_);
        ADK_LOG_INFO(LOGTAG "adding pulsesrc to pipeline");
        gst_bin_add(GST_BIN(pipeline_), pulsesrc_);
        bin_ele_stacks_.pipeline_stack.push(pulsesrc_);

        GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT,
            livesrc_parsers_.capsfilter);
        ADK_LOG_INFO(LOGTAG "adding capsfilter to pipeline");
        gst_bin_add(GST_BIN(pipeline_), livesrc_parsers_.capsfilter);
        bin_ele_stacks_.pipeline_stack.push(livesrc_parsers_.capsfilter);

        ADK_LOG_INFO(LOGTAG "Linking pulsesrc->capsfilter");
        if (!gst_element_link(pulsesrc_, livesrc_parsers_.capsfilter)) {
            ADK_LOG_ERROR(LOGTAG "%s:%d, Could not link pulsesrc->capsfilter",
                __func__, __LINE__);
            g_printerr("Could not link pulsesrc->capsfilter\n");
            return -1;
        }
    }
    if (caps != NULL)
        gst_caps_unref(caps);
    return 0;
}

bool MediaPlayerPrivate::SetSource(setup_info_t info) {
    ADK_LOG_INFO(LOGTAG "%s: Device added", __func__);

    if (!is_live_src_) {
        ADK_LOG_ERROR(LOGTAG "Not a LiveSource");
        return false;
    }
    /* During stream switch, initialize current stream format to UNKNOWN */
    current_stream_format_ = STREAM_FORMAT_UNKNOWN;

    if (device_status_ == GST_DEVICE_ACTIVE) {
        ADK_LOG_WARNING(LOGTAG "device is already active\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "device is already active\n");
        return true;
    }
    player_info_ = info;
    if(!is_relaunch_){
        ADK_LOG_DEBUG(LOGTAG " Not a relaunch\n");
        if (!StopActivePlayers()) {
            ADK_LOG_ERROR(LOGTAG " %s Unable to stop current running player",__func__);
            return false;
        }
    }
    is_relaunch_ = false;
    ADK_LOG_INFO(LOGTAG "%s: acquiring guarded lock of pipeline mutex", __func__);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: acquiring guarded lock of pipeline mutex", __func__);
    std::lock_guard<std::mutex> lock(pipeline_mutex_);
    ADK_LOG_INFO(LOGTAG "%s: acquired guarded lock of pipeline mutex", __func__);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: acquired guarded lock of pipeline mutex", __func__);
    /* Set device name to source, caps to capsfilter and
        add source and capsfilter to pipeline */
    if (CreateSourceBin(info) < 0) {
        ADK_LOG_ERROR(LOGTAG "%s:%d, Error in CreateSourceBin", __func__, __LINE__);
        return false;
    }

    /* On new device, reset the stream detectors sync/error mode */
    g_object_set(G_OBJECT(livesrc_parsers_.stream_detect), "decode-error", FALSE, NULL);
    g_object_set(G_OBJECT(livesrc_parsers_.pcm_stream_detect), "decode-error", FALSE, NULL);

    if (is_stream_pcm_) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Incoming stream type is PCM");
        ADK_LOG_INFO(LOGTAG "Incoming stream type is PCM");

        GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT,
            livesrc_parsers_.pcm_stream_detect);
        ADK_LOG_INFO(LOGTAG "adding pcm_stream_detect parser to pipeline");
        gst_bin_add(GST_BIN(pipeline_), livesrc_parsers_.pcm_stream_detect);
        bin_ele_stacks_.pipeline_stack.push(livesrc_parsers_.pcm_stream_detect);

        ADK_LOG_INFO(LOGTAG "Linking capsfilter->pcm_stream-detect parser");
        GST_DEBUG_OBJECT(pipeline_, "linking..capsfilter->pcm_stream_detect");
        if (!gst_element_link(livesrc_parsers_.capsfilter,
                livesrc_parsers_.pcm_stream_detect)) {
            ADK_LOG_ERROR(LOGTAG "Could not link capsfilter to pcm_stream_detect");
            g_printerr("Could not link capsfilter to pcm_stream_detect\n");
            return false;
        }

        device_status_ = GST_DEVICE_ACTIVE;
        gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_PLAYING);
    } else if (is_stream_dsd_) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Incoming stream type is DSD");
        ADK_LOG_INFO(LOGTAG "Incoming stream type is DSD");

        g_object_set(G_OBJECT(pulsedirectsink_), "tlength", 65536, NULL);
        if (chosen_dsd_path_ != dsd_path_)
            dsd_path_ = chosen_dsd_path_;

        if (dsd_path_ == DSD_PATH_NON_NATIVE) {
            uint64_t offset_us;
            ADK_LOG_INFO(LOGTAG " forming pipeline for non-native DSD");
            g_object_set (G_OBJECT(accumulator_), "do-accumulate", TRUE, "do-timestamp", TRUE, "out-buf-size", blocksize_, NULL);
            if (!gst_bin_add(GST_BIN(pipeline_), accumulator_)) {
                ADK_LOG_ERROR(LOGTAG "accumulator is not added\n");
                return false;
            }
            bin_ele_stacks_.pipeline_stack.push(accumulator_);

            GST_DEBUG_OBJECT(pipeline_, "linking..capsfilter->accumulator");
            ADK_LOG_INFO(LOGTAG "linking... capsfilter->accumulator");
            if (!gst_element_link(livesrc_parsers_.capsfilter, accumulator_)) {
                g_printerr("Could not link capsfilter->accumulator\n");
                ADK_LOG_ERROR(LOGTAG "Could not link capsfilter->accumulator");
                return false;
            }
            if (!gst_bin_add(GST_BIN(pipeline_), livesrc_decoders_.avdec_dsd)) {
                ADK_LOG_ERROR(LOGTAG "accumulator is not added\n");
                return false;
            }
            bin_ele_stacks_.pipeline_stack.push(livesrc_decoders_.avdec_dsd);
            GST_DEBUG_OBJECT(pipeline_, "linking..accumulator->decoder");
            ADK_LOG_INFO(LOGTAG "linking... accumulator->decoder");
            if (!gst_element_link(accumulator_, livesrc_decoders_.avdec_dsd)) {
                g_printerr("Could not link accumulator->decoder\n");
                ADK_LOG_ERROR(LOGTAG "Could not link accumulator->decoder");
                return false;
            }

            /* Add pulsedirectsink */
            GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, pulsedirectsink_);
            ADK_LOG_INFO(LOGTAG "adding pulsedirectsink to pipeline");
            gst_bin_add(GST_BIN(pipeline_), pulsedirectsink_);
            bin_ele_stacks_.pipeline_stack.push(pulsedirectsink_);

            GST_DEBUG_OBJECT(pipeline_, "linking..decoder->pulsedirectsink");
            ADK_LOG_INFO(LOGTAG "linking..decoder->pulsedirectsink");
            if (!gst_element_link(livesrc_decoders_.avdec_dsd, pulsedirectsink_)) {
                g_printerr("Could not link decoder->pulsedirectsink\n");
                ADK_LOG_ERROR(LOGTAG "Could not link decoder->pulsedirectsink");
                return false;
            }

            device_status_ = GST_DEVICE_ACTIVE;
            gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_PLAYING);
            cur_stream_type_ = GST_STREAM_TYPE_DSD;
            cur_codec_type_ = GST_CODEC_TYPE_DSD;
        } else if (dsd_path_ == DSD_PATH_NATIVE) {
            ADK_LOG_INFO(LOGTAG " forming pipeline for native DSD");
            g_object_set (G_OBJECT(accumulator_), "do-accumulate", TRUE, "do-timestamp", TRUE, "out-buf-size", blocksize_, NULL);
            if (!gst_bin_add(GST_BIN(pipeline_), accumulator_)) {
                ADK_LOG_ERROR(LOGTAG "accumulator is not added\n");
                return false;
            }
            bin_ele_stacks_.pipeline_stack.push(accumulator_);

            GST_DEBUG_OBJECT(pipeline_, "linking..capsfilter->accumulator");
            ADK_LOG_INFO(LOGTAG "linking... capsfilter->accumulator");
            if (!gst_element_link(livesrc_parsers_.capsfilter, accumulator_)) {
                g_printerr("Could not link capsfilter->accumulator\n");
                ADK_LOG_ERROR(LOGTAG "Could not link capsfilter->accumulator");
                return false;
            }
            g_object_set(G_OBJECT(pulsedirectsink_), "device", "offload0", NULL );
            GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, pulsedirectsink_);
            ADK_LOG_INFO(LOGTAG "adding pulsedirectsink to pipeline");
            gst_bin_add(GST_BIN(pipeline_), pulsedirectsink_);
            bin_ele_stacks_.pipeline_stack.push(pulsedirectsink_);

            GST_DEBUG_OBJECT(pipeline_, "linking..accumulator->pulsedirectsink");
            ADK_LOG_INFO(LOGTAG "linking..accumulator->pulsedirectsink");
            if (!gst_element_link(accumulator_, pulsedirectsink_)) {
                g_printerr("Could not link accumulator->pulsedirectsink\n");
                ADK_LOG_ERROR(LOGTAG "Could not link accumulator->pulsedirectsink");
                return false;
            }
            device_status_ = GST_DEVICE_ACTIVE;
            gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_PLAYING);
            cur_stream_type_ = GST_STREAM_TYPE_DSD;
            cur_codec_type_ = GST_CODEC_TYPE_DSD;
        }
    } else {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Incoming stream type is ENCODED");
        ADK_LOG_INFO(LOGTAG "Incoming stream type is ENCODED");

        if ((strcmp(sink_name_, "offload-low-latency") == 0)
            && cur_codec_type_ == GST_CODEC_TYPE_MAT) {
            g_object_set(G_OBJECT(pulsesrc_), "stream-flags", 0x0000220f, "buffer-time",
                (gint64)150000, "latency-time", (gint64)10000, NULL);
        }
        GST_DEBUG_OBJECT(pipeline_, "adding   %" GST_PTR_FORMAT,
            livesrc_parsers_.stream_detect);
        ADK_LOG_INFO(LOGTAG "Adding stream detect iec61937 parser to pipeline");
        gst_bin_add(GST_BIN(pipeline_), livesrc_parsers_.stream_detect);
        bin_ele_stacks_.pipeline_stack.push(livesrc_parsers_.stream_detect);
        GST_DEBUG_OBJECT(pipeline_, "linking..capsfilter->iec61937parser");
        ADK_LOG_INFO(LOGTAG "Linking capsfilter->iec61937parser");
        if (!gst_element_link(livesrc_parsers_.capsfilter,
                livesrc_parsers_.stream_detect)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link capsfilter -> iec61937parser\n");
            ADK_LOG_ERROR(LOGTAG "Could not link capsfilter -> iec61937parser\n");
            return false;
        }
        device_status_ = GST_DEVICE_ACTIVE;
        gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_PLAYING);
    }
    return true;
}

bool MediaPlayerPrivate::SetSource(std::string uri) {
    if (is_live_src_)
        return false;

    if (set_source_buffer_) {
        return false;
    }

    if (!gst_uri_is_valid(uri.c_str()))
        return false;

    GstState curState;
    GstState pending;
    auto stateChangeRet = gst_element_get_state(GST_ELEMENT(pipeline_), &curState, &pending, GST_CLOCK_TIME_NONE);
    ADK_LOG_INFO(LOGTAG " %s gst_element_get_state %d,  %d  %d\n",__func__, stateChangeRet, curState, pending);
    if (GST_STATE_CHANGE_FAILURE == stateChangeRet) {
       ADK_LOG_INFO(LOGTAG "%s GST_STATE_CHANGE_FAILURE ", __func__);
    }

    if(curState == GST_STATE_NULL) {
        if(!StopActivePlayers()) {
            ADK_LOG_ERROR(LOGTAG " %s Unable to stop current running player",__func__);
            return false;
        }
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_READY);

    if (ret == GST_STATE_CHANGE_SUCCESS) {
        if (compressed_offload_flag_)
            g_object_set(pipeline_, "uri", uri.c_str(), NULL);
        else
            g_object_set(uridecodebin_, "uri", uri.c_str(), NULL);
        ClearMetadata();
        return true;
    }

    return false;
}

bool MediaPlayerPrivate::SetSource(MediaPlayer::MediaInfo info,
    std::function<void(size_t size)> needDataCb,
    std::function<void(uint64_t offset)> seekDataCb,
    std::function<void(void)> enoughDataCb) {
    if (is_live_src_)
        return false;
    if (!StopActivePlayers()) {
        ADK_LOG_ERROR(LOGTAG " %s Unable to stop current running player",__func__);
        return false;
    }
    if (!info.format.empty()) {
        caps_ = gst_caps_from_string(info.format.c_str());
        is_raw_format_ = true;
        if (!caps_)
            return false;
    }

    set_source_buffer_ = true;
    needData = needDataCb;
    enoughData = enoughDataCb;
    seekData = seekDataCb;

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_READY);
    if (ret != GST_STATE_CHANGE_SUCCESS)
        return false;

    ClearMetadata();

    if (compressed_offload_flag_) {
        /* set appsrc to playbin */
        g_object_set(pipeline_, "uri", "appsrc://", NULL);
    } else {
        /* set appsrc to uridecodebin */
        g_object_set(uridecodebin_, "uri", "appsrc://", NULL);
    }

    return true;
}

bool MediaPlayerPrivate::SetSource(std::function<void(size_t size)> needDataCb,
    std::function<void(uint64_t size)> seekDataCb,
    std::function<void(void)> enoughDataCb) {
    MediaPlayer::MediaInfo unknown_media_format;
    unknown_media_format.format.clear();

    is_raw_format_ = false;
    return SetSource(
        unknown_media_format, needDataCb, seekDataCb, enoughDataCb);
}
bool MediaPlayerPrivate::PushBuffer(void *data, size_t size) {
    auto gst_buffer = gst_buffer_new_and_alloc(size);
    gst_buffer_fill(gst_buffer, 0, data, size);

    auto ret = gst_app_src_push_buffer(GST_APP_SRC(appsrc_), gst_buffer);

    return GstFlowReturnToBool(ret);
}
bool MediaPlayerPrivate::PushBuffer(void *data, size_t size,
    std::chrono::nanoseconds duration, std::chrono::nanoseconds timestamp) {
    auto gst_buffer = gst_buffer_new_and_alloc(size);
    gst_buffer_fill(gst_buffer, 0, data, size);

    auto dur = duration.count();
    auto ts = timestamp.count();

    GST_BUFFER_PTS(gst_buffer) = ts;
    GST_BUFFER_DURATION(gst_buffer) = dur;

    auto ret = gst_app_src_push_buffer(GST_APP_SRC(appsrc_), gst_buffer);

    return GstFlowReturnToBool(ret);
}

bool MediaPlayerPrivate::PushEndOfStream() {
    auto ret = gst_app_src_end_of_stream(GST_APP_SRC(appsrc_));

    return GstFlowReturnToBool(ret);
}

size_t MediaPlayerPrivate::GetBufferLevel() {
    if (!appsrc_)
        return 0;
    else
        return gst_app_src_get_current_level_bytes(appsrc_);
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

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
        EmitPropertyChangeSignal("LoopStatus");
#endif
    }
}

bool MediaPlayerPrivate::GetShuffleStatus() {
    return shuffle_status_;
}

void MediaPlayerPrivate::SetShuffleStatus(bool status) {
    if (onShuffleStatusChange && (shuffle_status_ != status)) {
        shuffle_status_ = status;

        onShuffleStatusChange(status);

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
        EmitPropertyChangeSignal("Shuffle");
#endif
    }
}

MediaPlayer::Result MediaPlayerPrivate::Play() {
    if (stream_type_ == MediaPlayer::StreamType::ControlOnly) {
        PlaybackStatusChanged(MediaPlayer::State::Playing);
        return MediaPlayer::Result::Success;
    }

    if ((is_live_src_) && (device_status_ == GST_DEVICE_INACTIVE)) {
        ADK_LOG_DEBUG("%s, "LOGTAG "Livesource MediaPlayer device is already inactive", app_name_.c_str());
        return MediaPlayer::Result::Failure;
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_PLAYING);
    auto res = GstToMediaPlayerResult(ret);

    return res;
}

MediaPlayer::Result MediaPlayerPrivate::Pause() {
    if (stream_type_ == MediaPlayer::StreamType::ControlOnly) {
        PlaybackStatusChanged(MediaPlayer::State::Paused);
        return MediaPlayer::Result::Success;
    }

    if ((is_live_src_) && (device_status_ == GST_DEVICE_INACTIVE)) {
        ADK_LOG_DEBUG("%s, "LOGTAG "Livesource MediaPlayer device is already inactive", app_name_.c_str());
        return MediaPlayer::Result::Failure;
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_PAUSED);
    auto res = GstToMediaPlayerResult(ret);

    return res;
}

MediaPlayer::Result MediaPlayerPrivate::Stop() {
    ADK_LOG_DEBUG(LOGTAG " IN %s",__func__);
    if (stream_type_ == MediaPlayer::StreamType::ControlOnly) {
        PlaybackStatusChanged(MediaPlayer::State::Stopped);
        return MediaPlayer::Result::Success;
    }

    if (is_live_src_) {
        ADK_LOG_DEBUG("%s, "LOGTAG "LiveSource type of MediaPlayer instance", app_name_.c_str());
        DeviceRemoved();
        return MediaPlayer::Result::Success;
    }

    auto ret = gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_NULL);
    ADK_LOG_DEBUG(LOGTAG " %s: Successfully set pipeline to NULL",__func__);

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

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    EmitPropertyChangeSignal("MinimumRate");
    EmitPropertyChangeSignal("MaximumRate");
#endif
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
    // TODO: Set the rate on pipeline based on the rate provide if the type
    // is URI
    rate_ = rate;

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
    EmitPropertyChangeSignal("Rate");
#endif
    return true;
}

bool MediaPlayerPrivate::SetRate(
    double rate G_GNUC_UNUSED, std::chrono::seconds position G_GNUC_UNUSED) {
    // TODO: Check if the type is application source buffer, valid position
    // value and set the rate on the pipeline
    return true;
}

bool MediaPlayerPrivate::SetRate(
    double rate G_GNUC_UNUSED, uint64_t offset G_GNUC_UNUSED) {
    // TODO: Check if the type is application source buffer, valid offset value
    // and set the rate on the pipeline
    return true;
}

std::chrono::nanoseconds MediaPlayerPrivate::GetDuration() {
    gint64 duration;

    if (gst_element_query_duration(
            GST_ELEMENT(pipeline_), GST_FORMAT_TIME, &duration)) {
        return std::chrono::nanoseconds(duration);
    } else {
        return std::chrono::nanoseconds(0);
    }
}

std::chrono::nanoseconds MediaPlayerPrivate::GetPosition() {
    gint64 position;

    if ((std::get<0>(GetCurrentState()) == MediaPlayer::State::Paused)
        || (std::get<0>(GetCurrentState()) == MediaPlayer::State::Playing)) {
        if (gst_element_query_position(
                GST_ELEMENT(pipeline_), GST_FORMAT_TIME, &position)) {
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

    if (gst_element_query(GST_ELEMENT(pipeline_), query)) {
        gst_query_parse_seeking(query, NULL, &seekable, &start, &end);
    }
    if(query) {
        gst_query_unref(query);
    }
    return seekable;
}

MediaPlayer::Result MediaPlayerPrivate::Seek(
    std::chrono::nanoseconds position) {
    auto start = position.count();
    GstState current_state;

    gst_element_get_state(
        GST_ELEMENT(pipeline_), &current_state, NULL, GST_CLOCK_TIME_NONE);
    if (current_state == GST_STATE_READY || current_state == GST_STATE_NULL) {
        seek_offset_ = position;

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
        EmitSeekedSignal(position.count() / 1000);
#endif
        return MediaPlayer::Result::Success;
    }

    /* for unknown format seek the duration may be -1 check for is_seekable */
    if (position <= GetDuration() || IsSeekable()) {
        if (gst_element_seek(GST_ELEMENT(pipeline_), 1.0, GST_FORMAT_TIME,
                GST_SEEK_FLAG_FLUSH, GST_SEEK_TYPE_SET, start,
                GST_SEEK_TYPE_NONE, GST_CLOCK_TIME_NONE)) {
#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
            EmitSeekedSignal(position.count() / 1000);
#endif
            return MediaPlayer::Result::Success;
        }
    }

    return MediaPlayer::Result::Failure;
}

MediaPlayer::State MediaPlayerPrivate::GetState() {
    if (stream_type_ == MediaPlayer::StreamType::ControlOnly)
        return control_only_mediaplayer_state_;

    GstState current_state;
    gst_element_get_state(
        GST_ELEMENT(pipeline_), &current_state, NULL, GST_CLOCK_TIME_NONE);

    return StateToEnum(current_state);
}

std::tuple<MediaPlayer::State, MediaPlayer::Result>
MediaPlayerPrivate::GetCurrentState() {
    std::tuple<MediaPlayer::State, MediaPlayer::Result> res;

    if (stream_type_ == MediaPlayer::StreamType::ControlOnly) {
        res = std::make_tuple(
            control_only_mediaplayer_state_, MediaPlayer::Result::Success);
        return res;
    }

    GstState current_state;
    auto ret =
        gst_element_get_state(GST_ELEMENT(pipeline_), &current_state, NULL, 0);

    res = std::make_tuple(
        StateToEnum(current_state), GstToMediaPlayerResult(ret));

    return res;
}

std::map<MediaPlayer::Tag, std::string> MediaPlayerPrivate::GetMetadata() {
    if (stream_type_ == MediaPlayer::StreamType::ControlOnly)
        return metadata_;

    metadata_[MediaPlayer::Tag::Duration] =
        std::to_string(GetDuration().count());

    if (pulsesink_) {
        GstPad *sink_pad = gst_element_get_static_pad(pulsesink_, "sink");
        GstCaps *sink_caps = gst_pad_get_current_caps(sink_pad);

        const GValue *val = gst_structure_get_value(
            gst_caps_get_structure(sink_caps, 0), "format");
        if (G_VALUE_HOLDS_STRING(val)) {
            metadata_[MediaPlayer::Tag::SampleFormat] = g_value_get_string(val);
        }

        val = gst_structure_get_value(
            gst_caps_get_structure(sink_caps, 0), "channels");
        if (G_VALUE_HOLDS_INT(val)) {
            metadata_[MediaPlayer::Tag::Channels] =
                std::to_string(g_value_get_int(val));
        }

        val = gst_structure_get_value(
            gst_caps_get_structure(sink_caps, 0), "rate");
        if (G_VALUE_HOLDS_INT(val)) {
            metadata_[MediaPlayer::Tag::SampleRate] =
                std::to_string(g_value_get_int(val));
        }

        gst_object_unref(GST_OBJECT(sink_pad));
        gst_caps_unref(sink_caps);
    }

    return metadata_;
}

void MediaPlayerPrivate::SetMetadata(
    std::map<MediaPlayer::Tag, std::string> m) {
    ClearMetadata();

    metadata_ = m;

    MetadataChanged();

    return;
}

void MediaPlayerPrivate::SetOnErrorCb(
    std::function<void(MediaPlayer::ErrorType error_type, std::string error_msg,
        std::string debug_msg)>
        onErrorCb) {
    onError = onErrorCb;
}

void MediaPlayerPrivate::SetOnAsyncDoneCb(
    std::function<void(void)> onAsyncDoneCb) {
    onAsyncDone = onAsyncDoneCb;
}

void MediaPlayerPrivate::SetOnEndOfStreamCb(
    std::function<void(void)> onEndOfStreamCb) {
    onEndOfStream = onEndOfStreamCb;
}

void MediaPlayerPrivate::SetOnStateChangedCb(
    std::function<void(MediaPlayer::State new_state)> onStateChangedCb) {
    onStateChanged = onStateChangedCb;
}

void MediaPlayerPrivate::SetOnMetadataChangedCb(
    std::function<void(void)> onMetadataChangedCb) {
    onMetadataChanged = onMetadataChangedCb;
}

void MediaPlayerPrivate::SetNextCb(std::function<void(void)> onNextCb) {
    onNext = onNextCb;
}

void MediaPlayerPrivate::SetPreviousCb(std::function<void(void)> onPreviousCb) {
    onPrevious = onPreviousCb;
}

void MediaPlayerPrivate::SetLoopModeChangeCb(
    std::function<void(MediaPlayer::LoopMode status)> onLoopModeChangeCb) {
    onLoopModeChange = onLoopModeChangeCb;
}

void MediaPlayerPrivate::SetShuffleStatusChangeCb(
    std::function<void(bool)> onShuffleStatusChangeCb) {
    onShuffleStatusChange = onShuffleStatusChangeCb;
}

void MediaPlayerPrivate::SetBufferingCb(
    std::function<void(unsigned int buffering_percent)> onBufferingCb) {
    onBuffering = onBufferingCb;
}

void MediaPlayerPrivate::SetOnMuteUpdatedCb(
    std::function<void(bool mute_state)> onMuteUpdatedCb) {
    onMuteUpdated = onMuteUpdatedCb;
}

void MediaPlayerPrivate::SetOnVolumeUpdatedCb(
    std::function<void(double volume)> onVolumeUpdatedCb) {
    onVolumeUpdated = onVolumeUpdatedCb;
}

void MediaPlayerPrivate::SetPlayCb(std::function<void(void)> onPlayCb) {
    onPlay = onPlayCb;
}

void MediaPlayerPrivate::SetPauseCb(std::function<void(void)> onPauseCb) {
    onPause = onPauseCb;
}

void MediaPlayerPrivate::SetPlayPauseCb(std::function<void(void)> onPlayPauseCb) {
    onPlayPause = onPlayPauseCb;
}

void MediaPlayerPrivate::SetStopCb(std::function<void(void)> onStopCb) {
    onStop = onStopCb;
}

void MediaPlayerPrivate::SetOnRateChangeRequestCallback(
    std::function<void(double)> onRateChangeRequestCb) {
    onRateChangeRequest = onRateChangeRequestCb;
}

void MediaPlayerPrivate::SetHigherSampleRate(bool flag) {
    higher_sample_rate_flag_ = flag;
}

void MediaPlayerPrivate::SetOnTotalPipelineDelayChangeCb(std::function<void(uint64_t)> onTotalPipelineDelayChangeCb) {
    onTotalPipelineDelayChange = onTotalPipelineDelayChangeCb;
}

void MediaPlayerPrivate::SetOnPlaybackLatencyChangeCb(std::function<void(uint64_t)> onPlaybackLatencyChangeCb) {
    onPlaybackLatencyChange = onPlaybackLatencyChangeCb;
    if (onPlaybackLatencyChange) {
        onPlaybackLatencyChange(delay_fields.ttp_offset);
    }

}

void MediaPlayerPrivate::DecodebinPadAddedCb(GstElement *element, GstPad *pad, gpointer user_data) {
    ADK_LOG_INFO(LOGTAG "----------------------------------------------------------------------------------------------------\n:");
//     GstCaps *caps = NULL;
//     auto priv = (MediaPlayerPrivate *)user_data;

//     priv->SetHigherSampleRate(false);
//     caps = gst_pad_get_current_caps(pad);

//     if (caps) {
//         const GstStructure *s = NULL;
//         const GValue *val = NULL;
//         int channels = 0;
//         int rate = 0;

//         s = gst_caps_get_structure(caps, 0);
//         val = gst_structure_get_value(s, "channels");
//         if (val) {
//             channels = g_value_get_int(val);
//             priv->channel_count_ = channels;
//         }
//         val = NULL;
//         val = gst_structure_get_value(s, "rate");
//         if (val) {
//             rate = g_value_get_int(val);
//             if (rate > MAXRATE)
//                 priv->SetHigherSampleRate(true);
//         }
//         gst_caps_unref(caps);
//     }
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
            if (priv->higher_sample_rate_flag_)
                g_object_set(element, "resample-method", 4, "quality", 0, NULL);
        }
        if (g_strcmp0(name, "pulsesink") == 0) {
            if (priv->channel_count_ == 1) {
                // AVS Speech Reponses are MONO, Remap channels for better user experience
                if (priv->stream_type_ != MediaPlayer::StreamType::VoiceUI) {
                    // Set pulseaudio stream with PA_STREAM_NO_REMAP_CHANNELS
                    // Don't remap channels by their name, instead map them simply by their index
                    g_object_set(element, "stream-flags", 0x00000010, NULL);
                }
            }
        }
    }
}

int MediaPlayerPrivate::link_topology_plugins() {
    const gchar *name1;
    const gchar *name2;
    for (auto ele1 = plugin_vector_.begin(); ele1 != plugin_vector_.end(); ++ele1) {
        g_object_get(G_OBJECT(*ele1), "name", &name1, NULL);
        std::unique_ptr<const gchar, gcharFree> name1_ptr {name1};
        if (plugin_vector_.end() == (ele1 + 1)) {
            break;
        }
        g_object_get(G_OBJECT(*(ele1 + 1)), "name", &name2, NULL);
        std::unique_ptr<const gchar, gcharFree> name2_ptr {name2};
        if (!gst_element_link(*ele1, *(ele1 + 1))) {
            ADK_LOG_ERROR(LOGTAG "%s and %s were not linked\n", name1, name2);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG "%s and %s were linked\n", name1, name2);
        }
    }
    return 0;
}
#ifdef MELOD_DOLBY_PP_PLUGINS
int MediaPlayerPrivate::CreateVirtualxPPBin(GstElement *element) {
    const gchar *name;
    const gchar *name1;
    const gchar *name2;
    GstElement *sink;

    if (is_ttp_enabled_) {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsedirectsink");
        sink = pulsedirectsink_;
    } else {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsesink");
        sink = pulsesink_;
    }

    disable_drc_ = false;
    g_print("%s:%d IS DRC present:%d\n", __func__,  __LINE__, disable_drc_);
    g_object_get(G_OBJECT(element), "name", &name, NULL);
    std::unique_ptr<const gchar, gcharFree> name_ptr {name};

    if (!SetDefaultPPElements()) {
        ADK_LOG_INFO(LOGTAG "%s:SetDefaultPPElements failed", __func__);
        return -1;
    }

    if (!AddMelodBinToPipeline()) {
        return -1;
    }

    if(plugin_vector_.size() > 0){
        g_object_get(G_OBJECT(plugin_vector_[0]), "name", &name1, NULL);
        std::unique_ptr<const gchar, gcharFree> name1_ptr {name1};
        GST_DEBUG_OBJECT(pipeline_, "linking..%s -> %s", name, name1);
        ADK_LOG_INFO(LOGTAG " linking..%s-> %s", name, name1);
        if (!gst_element_link(element, plugin_vector_[0])) {
            ADK_LOG_ERROR(LOGTAG " Could not link %s to %s", name, name1);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG " Linked %s to %s\n", name, name1);
        }

        if (link_topology_plugins() < 0) {
            ADK_LOG_ERROR(LOGTAG "PP plugins were not linked properly\n");
            return -1;
        }

        g_object_get(G_OBJECT(plugin_vector_.back()), "name", &name2, NULL);
        std::unique_ptr<const gchar, gcharFree> name2_ptr {name2};
        ADK_LOG_INFO(LOGTAG " linking..%s->melodbin\n", name2);
        GST_DEBUG_OBJECT(pipeline_, "linking..%s->melodbin", name2);
        if (!gst_element_link(plugin_vector_.back(), melod_postproc_bin_)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link %s to melodbin\n", name2);
            ADK_LOG_ERROR(LOGTAG " Could not link %s to melodbin\n", name2);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG "linked %s to melodbin\n", name2);
        }
    } else {
        ADK_LOG_INFO(LOGTAG " linking..%s->melodbin\n", name);
        GST_DEBUG_OBJECT(pipeline_, "linking..%s->melodbin", name);
        if (!gst_element_link(element, melod_postproc_bin_)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link %s to melodbin\n", name);
            ADK_LOG_ERROR(LOGTAG " Could not link %s to melodbin\n", name);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG "linked %s to melodbin\n", name);
        }
    }
    GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, sink);
    ADK_LOG_INFO(LOGTAG " adding sink\n");
    if (!gst_bin_add(GST_BIN(pipeline_), sink)) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add sink to pipeline\n");
        ADK_LOG_ERROR(LOGTAG "couldn't add sink to pipeline\n");
        return GST_PAD_PROBE_DROP;
    } else {
        ADK_LOG_INFO(LOGTAG " added sink to pipeline\n");
        bin_ele_stacks_.pipeline_stack.push(sink);
        ADK_LOG_INFO(LOGTAG " size of bin vector:%d\n",
            bin_ele_stacks_.pipeline_stack.size());
    }

    ADK_LOG_INFO(LOGTAG " linking..melodbin -> sink\n");
    GST_DEBUG_OBJECT(pipeline_, "linking.. melodBin -> sink\n");

    if (!gst_element_link_many(melod_postproc_bin_, sink, NULL)) {
        ADK_LOG_ERROR(LOGTAG " Could not link melodBin to sink\n");
        return GST_PAD_PROBE_DROP;
    } else {
        ADK_LOG_INFO(LOGTAG "linked melodBin to sink\n");
    }

    return 0;
}

bool MediaPlayerPrivate::AddMelodBinToPipeline() {
    if (!melod_postproc_bin_) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "melod_postproc_bin_ is null\n");
        ADK_LOG_ERROR(LOGTAG " melod_postproc_bin_ is null\n");
        return false;
    }

    GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, melod_postproc_bin_);
    ADK_LOG_INFO(LOGTAG " adding melod to pipeline\n");
    if (!gst_bin_add(GST_BIN(pipeline_), melod_postproc_bin_)) {
        if (!gst_bin_get_by_name(GST_BIN(pipeline_), adk::mediaplayerlib::kMelodBin)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add melod to pipeline\n");
            ADK_LOG_ERROR(LOGTAG " couldn't add melod to pipeline\n");
            return false;
        }
    } else {
        ADK_LOG_INFO(LOGTAG " added melod to pipeline\n");
        bin_ele_stacks_.pipeline_stack.push(melod_postproc_bin_);
        ADK_LOG_INFO(LOGTAG " size of bin vector:%d\n",
            bin_ele_stacks_.pipeline_stack.size());
    }
    return true;
}
void MediaPlayerPrivate::UpdateVolumeLeveler(){
    ADK_LOG_INFO(LOGTAG " %s: Updating the volume leveler for doly regular graph\n",  __func__);
    volume_leveler_t vol_leveler = {0};

    vol_leveler.volume_leveler_enable = true;
    vol_leveler.is_valid_vol_lev_en = 1;
    vol_leveler.volume_leveler_amount = 7;
    vol_leveler.is_valid_vol_lev_amt = 1;

    g_object_set(G_OBJECT(dap_), "volume-leveler", &vol_leveler, NULL);

    //checking the value set
    volume_leveler_t *vol = NULL;
    g_object_get(G_OBJECT(dap_), "volume-leveler", &vol, NULL);
    if (!vol)
        ADK_LOG_INFO(LOGTAG " %s could not extract value", __func__);
    else{
        ADK_LOG_INFO(LOGTAG " %s value of volume leveler amount after updating is : %d\n", __func__, vol->volume_leveler_amount);
        ADK_LOG_INFO(LOGTAG " %s value of volume leveler enable after updating is : %d\n", __func__, vol->volume_leveler_enable);
    }
}

bool MediaPlayerPrivate::RelaunchPipeline(){
    ADK_LOG_DEBUG(LOGTAG " Realaunching the pipeline for the property to come in effect\n");
    GstState curState;
    GstState pending;

    auto stateChangeRet = gst_element_get_state(GST_ELEMENT(pipeline_), &curState, &pending, GST_CLOCK_TIME_NONE);
    // Only stop if currently not stopped.
    if (curState != GST_STATE_NULL) {
        ADK_LOG_INFO(LOGTAG "DeviceRemoved State curState NULL \n");
        is_relaunch_ = true;
        DeviceRemoved();
        ADK_LOG_DEBUG(LOGTAG " Device removal is done\n");
        if(!SetSource(player_info_)){
            ADK_LOG_ERROR(LOGTAG " Unable to restart pipeline\n");
            return false;
        }
        ADK_LOG_DEBUG(LOGTAG " Able to restart pipeline\n");
    }
    return true;
}

int MediaPlayerPrivate::CreateDolbyPPBin(GstElement *element) {
    const gchar *name;
    GstElement *pp_element;
    const gchar *name1;
    const gchar *name2;
    GstElement *sink;
    GstElement *temp;
    std::unique_ptr<const gchar, gcharFree> name_ptr;
    std::unique_ptr<const gchar, gcharFree> name1_ptr;
    std::unique_ptr<const gchar, gcharFree> name2_ptr;
    bool is_melodbin_required = true;

    ADK_LOG_INFO(LOGTAG " Current value of is_doldy_direct_decoding_enabled is %d\n",
        is_doldy_direct_decoding_enabled_);
    ADK_LOG_INFO(LOGTAG " Current dolby graph is %d\n", dolby_graph_);

    if (is_ttp_enabled_) {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsedirectsink");
        sink = pulsedirectsink_;
    } else {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsesink");
        sink = pulsesink_;
    }

    g_object_get(G_OBJECT(element), "name", &name, NULL);
    name_ptr.reset(name);

    // if tuning mode is enabled and current codec type is MAT
    if (is_mat_tuning_mode_enabled && cur_codec_type_ == GST_CODEC_TYPE_MAT) {
        //configure mat and thdec
        ConfigureMatTuningMode();
        decode_only_ = true;
    }

    if(!decode_only_){
        ADK_LOG_INFO(LOGTAG " Dolby decoding only is not enabled\n");
        if (!SetDefaultPPElements()) {
            ADK_LOG_INFO(LOGTAG " %s: SetDefaultPPElements failed", __func__);
            disable_drc_ = false;
            return -1;
        }
        pp_element = gst_bin_get_by_name(GST_BIN(pipeline_), "dap");
        if (pp_element) {
            ADK_LOG_INFO(LOGTAG " DAP is enabled in topology\n");
            InitDolbyRelated();
        } else {
            dolby_graph_ = GST_GRAPH_TYPE_IIDK;
        }
        pp_element = gst_bin_get_by_name(GST_BIN(pipeline_), "audioresampler");
        if (pp_element) {
            g_object_set(G_OBJECT(pp_element), "mode", 1, NULL);
        }

        if(is_decoder_dap_enabled_){
            dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_DAP;
            ADK_LOG_INFO(LOGTAG " Dolby decoding + DAP is enabled\n");
        }
        if (!is_doldy_direct_decoding_enabled_){
            ADK_LOG_INFO(LOGTAG " Dolby direct decoding is not enabled\n");
            ResetDirectDecodingConfigure();
        }

        ADK_LOG_INFO(LOGTAG " Current dolby graph is %d\n", dolby_graph_);
        ADK_LOG_INFO(LOGTAG " Current speaker mask is %llu\n", spkr_mask_);

        if (dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP || dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR ||
            dolby_graph_ == GST_GRAPH_TYPE_IIDK) {
            GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, oar_);
            ADK_LOG_INFO(LOGTAG " Adding oar to the pipeline");
            if (!gst_bin_add(GST_BIN(pipeline_), oar_)) {
                ADK_LOG_ERROR(LOGTAG " Couldn't add oar to pipeline\n");
                return -1;
            } else {
                ADK_LOG_INFO(LOGTAG " added oar to pipeline\n");
                bin_ele_stacks_.pipeline_stack.push(oar_);
                ADK_LOG_INFO(LOGTAG " size of bin vector:%d\n",
                    bin_ele_stacks_.pipeline_stack.size());
            }
        }
        /* Regular dolby graph */
        if (dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP || dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP) {
            /* Regular dolby graph */
            if(!is_melod_bm_present_){
                ADK_LOG_DEBUG(LOGTAG " %s:%d Melod BM is not present in topology\n", __func__, __LINE__);
                is_melodbin_required = false;
            } else {
                ADK_LOG_DEBUG(LOGTAG " %s:%d Melod BM is present in topology\n", __func__, __LINE__);
                is_melodbin_required = true;
            }
            disable_drc_ = true;
            UpdateVolumeLeveler();
            if(dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP){
                ADK_LOG_DEBUG(LOGTAG " DOLBY GRAPH is Regular\n");
                auto it =  plugin_vector_.begin();
                g_print("Before insertion\n");
                for(it=plugin_vector_.begin(); it != plugin_vector_.end(); it++){
                    gchar *n;
                    g_object_get(G_OBJECT(*it), "name", &n, NULL);
                    g_print("%s\t", n);
                    g_free(n);
                }
                g_print("\n");
                it = plugin_vector_.begin();
                plugin_vector_.insert(it, oar_);
                g_print("After insertion\n");
                auto itr = plugin_vector_.begin();
                for(itr=plugin_vector_.begin(); itr != plugin_vector_.end(); itr++){
                    gchar *n;
                    g_object_get(G_OBJECT(*itr), "name", &n, NULL);
                    g_print("%s\t", n);
                    g_free(n);
                }
                g_print("\n");
            } else if(dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP) {
                ADK_LOG_DEBUG(LOGTAG " DOLBY GRAPH is DAC + DAP\n");
            }
        } else if (dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR) {
            /* Extended dolby graph */
            ADK_LOG_DEBUG(LOGTAG " DOLBY GRAPH is extended\n");
            disable_drc_ = false;
            auto it =  plugin_vector_.begin();
            g_print("Before inserting OAR\n");
            for(it=plugin_vector_.begin(); it != plugin_vector_.end(); it++){
                gchar *n;
                g_object_get(G_OBJECT(*it), "name", &n, NULL);
                g_print("%s\t", n);
            }
            g_print("\n");
            it = std::find(plugin_vector_.begin(), plugin_vector_.end(), dap_);
            plugin_vector_.insert(it+1, oar_);
            g_print("After inserting OAR\n");
            it = plugin_vector_.begin();
            for(it = plugin_vector_.begin(); it != plugin_vector_.end(); it++){
                gchar *n;
                g_object_get(G_OBJECT(*it), "name", &n, NULL);
                g_print("%s\t", n);
            }
            g_print("\n");
        } else if(dolby_graph_ == GST_GRAPH_TYPE_IIDK){
            ADK_LOG_INFO(LOGTAG "DAP is not enabled in  topology, we need melod DRC\n");
            auto it =  plugin_vector_.begin();
            g_print("Before insertion\n");
            for(it=plugin_vector_.begin(); it != plugin_vector_.end(); it++){
                gchar *n;
                g_object_get(G_OBJECT(*it), "name", &n, NULL);
                g_print("%s\t", n);
            }
            g_print("\n");
            it = plugin_vector_.begin();
            plugin_vector_.insert(it, oar_);
            g_print("After insertion\n");
            auto itr = plugin_vector_.begin();
            for(itr=plugin_vector_.begin(); itr != plugin_vector_.end(); itr++){
                gchar *n;
                g_object_get(G_OBJECT(*itr), "name", &n, NULL);
                g_print("%s\t", n);
            }
            g_print("\n");
        }
        g_object_get(G_OBJECT(plugin_vector_[0]), "name", &name1, NULL);
        name1_ptr.reset(name1);
        GST_DEBUG_OBJECT(pipeline_, "linking..%s->%s\n", name, name1);
        ADK_LOG_INFO(LOGTAG " linking..%s->%s\n", name, name1);
        if (!gst_element_link(element, plugin_vector_[0])) {
            ADK_LOG_ERROR(LOGTAG "Could not link %s to %s\n", name, name1);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG " Linked %s to %s\n", name, name1);
        }
        if (link_topology_plugins() < 0) {
           ADK_LOG_ERROR(LOGTAG "PP plguns were not linked properly\n");
            return -1;
        }
        if(is_doldy_direct_decoding_enabled_){
            /* Dolby direct decoding */
            ADK_LOG_INFO(LOGTAG " Dolby direct decoding is enabled\n");
            is_melodbin_required = false; //need clarity
            DirectDecodingConfigure(&spkr_mask_);
        }
        if(!is_melodbin_required){
            ADK_LOG_DEBUG(LOGTAG " %s:%d Melod Bin is not needed\n", __func__, __LINE__);
            temp = plugin_vector_.back();
        } else {
            ADK_LOG_DEBUG(LOGTAG " %s:%d Melod Bin is needed\n", __func__, __LINE__);
            if (!AddMelodBinToPipeline()) {
                ADK_LOG_ERROR(LOGTAG " Couldn't add melodbin to pipeline\n");
                return -1;
            }
            g_object_get(G_OBJECT(plugin_vector_.back()), "name", &name1, NULL);
            name1_ptr.reset(name1);
            ADK_LOG_INFO(LOGTAG " linking..%s->melod\n", name1);
            GST_DEBUG_OBJECT(pipeline_, "linking..%s->melodbin", name1);
            if (!gst_element_link(plugin_vector_.back(), melod_postproc_bin_)) {
                GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link %s to melodbin\n", name1);
                ADK_LOG_ERROR(LOGTAG " Could not link %s to melodbin\n", name1);
                return -1;
            } else {
                ADK_LOG_INFO(LOGTAG "linked %s to melodbin\n", name1);
            }
            temp = melod_postproc_bin_;
        }
    } else {
        /* Dolby decode only */
        dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_ONLY;
        ADK_LOG_INFO(LOGTAG " Dolby decoding only is enabled\n");
        temp = element;
    }

    ADK_LOG_INFO(LOGTAG " LAST: Current dolby graph is %d\n", dolby_graph_);
    ADK_LOG_INFO(LOGTAG " LAST: Current speaker mask is %llu\n", spkr_mask_);
    GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, sink);
    ADK_LOG_INFO(LOGTAG " adding sink\n");
    if (!gst_bin_add(GST_BIN(pipeline_), sink)) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add sink to pipeline\n");
        ADK_LOG_ERROR(LOGTAG "couldn't add sink to pipeline\n");
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG " added sink to pipeline\n");
        bin_ele_stacks_.pipeline_stack.push(sink);
        ADK_LOG_INFO(LOGTAG " size of bin vector:%d\n",
            bin_ele_stacks_.pipeline_stack.size());
    }
    g_object_get(G_OBJECT(temp), "name", &name2, NULL);
    name2_ptr.reset(name2);
    ADK_LOG_INFO(LOGTAG " linking..%s->sink\n", name2);
    GST_DEBUG_OBJECT(pipeline_, "linking..%s->sink", name2);

    if (!gst_element_link_many(temp, sink, NULL)) {
        g_printerr("Could not link %s to sink\n", name2);
        ADK_LOG_ERROR(LOGTAG " Could not link %s to sink\n", name2);
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG "linked %s to sink\n", name2);
        if(strcmp(name2, "melod_postproc_bin") == 0){
            ADK_LOG_DEBUG(LOGTAG " linking melodbin internals\n");
        }
    }
    return 0;
}
#endif

int MediaPlayerPrivate::InitElements() {
    ADK_LOG_INFO(LOGTAG "Initializing the elements required for livesource\n");
    /* Create source and sink elements required */
    pulsesrc_ = gst_element_factory_make("pulsesrc", "pulsesrc");
    pulsesink_ = gst_element_factory_make("pulsesink", "pulsesink");
    pulsedirectsrc_ = gst_element_factory_make("pulsedirectsrc",
        "pulsedirectsrc");
    pulsedirectsink_ = gst_element_factory_make("pulsedirectsink",
        "pulsedirectsink");
    filesink_ = gst_element_factory_make("filesink",
        "filesink");

    g_object_set(G_OBJECT(filesink_), "location", "/data/dump.wav", NULL);

    SetupDelayProbe(pulsedirectsink_);
    /* to handle flush events at the sink element caused due to any
      upstream events in the pipeline */
    SetupSinkFlushProbe(pulsedirectsink_);

    if (NULL == pulsesrc_ || NULL == pulsesink_ || NULL == pulsedirectsrc_
        || NULL == pulsedirectsink_) {
        ADK_LOG_ERROR(LOGTAG "Couldn't create all te source and sink plugins");
        return -1;
    }

    /* Create capsfilter and parser elements */
    livesrc_parsers_.capsfilter = gst_element_factory_make(
        "capsfilter", "mpl_capsfilter");
#ifdef MELOD_DOLBY_PP_PLUGINS
    livesrc_parsers_.stream_detect = gst_element_factory_make(
        "dolbystreamdetect", "iec61937parser");
#endif
    livesrc_parsers_.pcm_stream_detect = gst_element_factory_make(
        "pcmstreamdetect", "pcmdetector");
    if (NULL == livesrc_parsers_.capsfilter) {
        ADK_LOG_ERROR(LOGTAG "Couldn't create capsfilter\n");
        return -1;
    }

    if((NULL == livesrc_parsers_.pcm_stream_detect) && (NULL == livesrc_parsers_.stream_detect)){
        ADK_LOG_ERROR(LOGTAG "Couldn't create both PCM and encoded stream parser\n");
        return -1;
    }

    if (NULL == livesrc_parsers_.pcm_stream_detect) {
        ADK_LOG_WARNING(LOGTAG "Couldn't create PCM stream parser!!! Valve plugin will be created\n");
        livesrc_parsers_.pcm_stream_detect = gst_element_factory_make("valve", "pcmdetector_passthrough");
        g_object_set(G_OBJECT(livesrc_parsers_.pcm_stream_detect), "drop", TRUE, NULL);
    } else {
        if (disable_dtscd_)
            g_object_set(G_OBJECT(livesrc_parsers_.pcm_stream_detect), "disable-dtscd", TRUE, NULL);
        else
            g_object_set(G_OBJECT(livesrc_parsers_.pcm_stream_detect), "disable-dtscd", FALSE, NULL);
    }

    if (NULL == livesrc_parsers_.stream_detect) {
        ADK_LOG_WARNING(LOGTAG " encoded stream parser not found!!! Valve plugin will be created\n");
        livesrc_parsers_.stream_detect = gst_element_factory_make("valve", "iec61937parser_passthrough");
        g_object_set(G_OBJECT(livesrc_parsers_.stream_detect), "drop", TRUE, NULL);
    } else {
        if (disable_dtscd_)
            g_object_set(G_OBJECT(livesrc_parsers_.stream_detect), "disable-dtscd", TRUE, NULL);
        else
            g_object_set(G_OBJECT(livesrc_parsers_.stream_detect), "disable-dtscd", FALSE, NULL);
    }

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "TTP ENABLED : %d", is_ttp_enabled_);
    ADK_LOG_INFO(LOGTAG "TTP enabled: %d", is_ttp_enabled_);
    if (is_ttp_enabled_) {
        gst_pipeline_use_clock(GST_PIPELINE(pipeline_), NULL);
        g_object_set(G_OBJECT(pulsedirectsrc_), "capture-timestamp", TRUE, NULL);
        //g_object_set(G_OBJECT(pulsedirectsrc_), "provide-clock", FALSE, NULL );
        g_object_set(G_OBJECT(livesrc_parsers_.stream_detect),
            "interpolate-timestamp", TRUE, NULL);
         g_object_set(G_OBJECT(livesrc_parsers_.pcm_stream_detect),
            "interpolate-timestamp", TRUE, NULL);
    } else {
        if (latency_ == LATENCY_LOW)
            g_object_set(G_OBJECT(pulsesrc_), "stream-flags", 0x0000220f,
                "buffer-time", (gint64)40000, "latency-time", (gint64)10000,
                NULL);
        else
            g_object_set(G_OBJECT(pulsesrc_), "stream-flags", 0x0000220f,
                "buffer-time", (gint64)600000, NULL);
    }

    /* Set encoding format to DSD */
    // g_object_set(G_OBJECT(pulsedirectsrc_), "encoding-format", "dsd", NULL);
    /* Set tlength property for pulsedirectsink to DSD out buffer size */
    g_object_set(G_OBJECT(pulsedirectsink_), "tlength", 40, NULL);
    accumulator_ = gst_element_factory_make("accumulator", "accumulator");
    if (NULL == accumulator_) {
        ADK_LOG_WARNING(LOGTAG "Couldn't create accumulator !!! Valve plugin will be created\n");
        accumulator_ = gst_element_factory_make("valve", "accumulator_passthrough");
        g_object_set(G_OBJECT(accumulator_), "drop", TRUE, NULL);
    }

    if (is_ttp_enabled_) {
        sink_props_ = gst_structure_from_string("sink_props,media.role=music", NULL);
        g_object_set(G_OBJECT(pulsedirectsink_), "timestamp", TRUE, NULL);
        g_object_set(G_OBJECT(pulsedirectsink_), "stream-properties", sink_props_, NULL);
    } else {
        sink_props_ = gst_structure_from_string("sink_props,media.role=music", NULL);
        if (latency_ == LATENCY_LOW)
            g_object_set(G_OBJECT(pulsesink_), "stream-flags", 0x0000220b,
                "buffer-time", (gint64)150000, "latency-time", (gint64)4000,
                "device", SINKOFFLOAD0, "sync", FALSE, "prebuf", (gint)0,
                "stream-properties", sink_props_, NULL);
        else
            g_object_set(G_OBJECT(pulsesink_), "stream-flags", 0x0000220b,
                "device", SINKOFFLOAD0, "slave-method", 2,
                "stream-properties", sink_props_, NULL);
    }
    dolby_audio_convert_ =  gst_element_factory_make("audioconvert", "dolby_audio_convert");
    dolby_caps_filter_ =  gst_element_factory_make("capsfilter", "dolby_caps_filter");

    if (!dolby_audio_convert_ && !dolby_caps_filter_) {
        gst_object_unref(dolby_audio_convert_);
        dolby_audio_convert_ = NULL;
        gst_object_unref(dolby_caps_filter_);
        dolby_caps_filter_ = NULL;
        g_printerr("couldn't create audioconvert and capsfilter element\n");
    }
    return 0;
}

int MediaPlayerPrivate::CreateDecoders() {
    /* create result bin */
    decoder_bin_ = gst_bin_new("Decoder-Bin");
    if (NULL == decoder_bin_) {
        ADK_LOG_ERROR(LOGTAG "Failed to create decoder bin");
        return -1;
    }
    livesrc_decoders_.livesrcdec = decoder_bin_;

    /* create elements  */
    livesrc_decoders_.avdec_dsd = gst_element_factory_make(
        "avdec_dsd_msbf_planar", "avdec_dsd");
    if (NULL == livesrc_decoders_.avdec_dsd) {
        ADK_LOG_ERROR(LOGTAG "Failed to create dsd avdecoder");
        return -1;
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    livesrc_decoders_.ddpdec = gst_element_factory_make("ddpdec", "ddp_decoder");
    if (livesrc_decoders_.ddpdec) {
        if (!disable_ddp_force_timeslice_decoding_)
            g_object_set(
                G_OBJECT(livesrc_decoders_.ddpdec),
                "force-timeslice-decoding", true, NULL);
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT,
            "Dolby Digital Plus decoder not found!"
            "All the ddp buffers will be dropped");
        ADK_LOG_WARNING(LOGTAG
            "Dolby digital plus decoder is not found!"
            "All the ddp buffers will be dropped");
        livesrc_decoders_.ddpdec = gst_element_factory_make(
            "valve", "ddp_decoder_valve");
        g_object_set(G_OBJECT(livesrc_decoders_.ddpdec), "drop", TRUE, NULL);
    }

    livesrc_decoders_.matdec = gst_element_factory_make("matdec", "mat_decoder");
    if (!livesrc_decoders_.matdec) {
        GST_CAT_WARNING(GST_CAT_DEFAULT,
            "Dolby MAT decoder not found! All the MAT buffers will be dropped");
        ADK_LOG_WARNING(LOGTAG
            "Dolby MAT decoder not found!"
            "All the MAT buffers will be dropped");
        livesrc_decoders_.matdec = gst_element_factory_make(
            "valve", "mat_decoder_valve");
        g_object_set(G_OBJECT(livesrc_decoders_.matdec), "drop", TRUE, NULL);
    }

    livesrc_decoders_.thdec = gst_element_factory_make("thdec", "truehd_decoder");
    if (!livesrc_decoders_.thdec) {
        livesrc_decoders_.thdec =
            gst_element_factory_make("identity", "truehd_decoder_passthrough");
        GST_CAT_WARNING(GST_CAT_DEFAULT,
            "Dolby TrueHD decoder not found!"
            "All the TrueHD buffers will be dropped");
        ADK_LOG_WARNING(LOGTAG
            "Dolby TrueHD decoder not found!"
            "All the TrueHD buffers will be dropped");
    }
    if (dtsdecprops_.dts_disable_imax_)
        livesrc_decoders_.dtsxdec = gst_element_factory_make(
            "dtshddec", "dtshd_decoder");
    else if (dtsdecprops_.dts_enable_pro_)
        livesrc_decoders_.dtsxdec = gst_element_factory_make(
            "dtsxprodec", "dtsxpro_decoder");
    else
        livesrc_decoders_.dtsxdec = gst_element_factory_make(
            "dtsxdec", "dtsx_decoder");
    if (livesrc_decoders_.dtsxdec) {
        g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec),
            "spkrout", dtsdecprops_.dts_spkr_mask_, NULL);
        if (!dtsdecprops_.dts_disable_imax_) {
            g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec),
                "sett1ccmode", dtsdecprops_.sett1ccmode_, NULL);
            g_object_set(
                G_OBJECT(livesrc_decoders_.dtsxdec),
                "extpp_basslevel", dtsdecprops_.extpp_basslevel_, NULL);
            g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec),
                "extpp_dynamics", dtsdecprops_.extpp_dynamics_, NULL);
            g_object_set(
                G_OBJECT(livesrc_decoders_.dtsxdec),
                "extpp_speakersize", dtsdecprops_.extpp_speakersize_, NULL);
            g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec),
                "small-speaker-mask", dtsdecprops_.tbhdx_small_spkr_mask_, NULL);
        }
        if (dtsdecprops_.dts_enable_pro_) {
            if (dtsdecprops_.directmode_ == TRUE)
                g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec), "enabledirectmode", TRUE, NULL);
            else
                g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec), "disabledirectmode", TRUE, NULL);
            if (dtsdecprops_.blindparma_ == TRUE)
                g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec), "enableblindparma", TRUE, NULL);
            else
                g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec), "disableblindparma", TRUE, NULL);
            g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec),
                "nodialnorm", dtsdecprops_.nodialnorm_, NULL);
            g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec),
                "sett1ccmode", dtsdecprops_.sett1ccmode_, NULL);
        }

    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT,
            "DTS decoder not found! All the dts buffers will be dropped");
        ADK_LOG_WARNING(LOGTAG
            "DTS decoder not found!"
            "All the dts buffers will be dropped");
        livesrc_decoders_.dtsxdec = gst_element_factory_make(
            "valve", "dtsx_decoder_valve");
        g_object_set(G_OBJECT(livesrc_decoders_.dtsxdec), "drop", TRUE, NULL);
    }
#endif
    livesrc_decoders_.decbin = gst_element_factory_make("decodebin", "decodebin");
    if (!livesrc_decoders_.decbin) {
        GST_CAT_WARNING(GST_CAT_DEFAULT,
            "Decode bin not found!"
            "All the non dolby encoded buffers will be dropped");
        ADK_LOG_WARNING(LOGTAG
            "Decode bin not found!"
            "All the non dolby encoded buffers will be dropped");
        livesrc_decoders_.decbin = gst_element_factory_make(
            "valve", "decbin_parser_valve");
        g_object_set(G_OBJECT(livesrc_decoders_.decbin), "drop", TRUE, NULL);
    }
    cur_codec_type_ = GST_CODEC_TYPE_DDP;
    return 0;
}  // namespace adk

void MediaPlayerPrivate::SetCallbacks() {
    GstPad *pad;

    /* Attach probe to monitor caps change of iec61937 parser*/
    if (livesrc_parsers_.stream_detect) {
        pad = gst_element_get_static_pad(livesrc_parsers_.stream_detect, "src");
        gst_pad_add_probe(pad,
            (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
            StreamDetectPadProbeCallback, this, NULL);
        gst_object_unref(pad);
    }
    /* Attach probe to monitor caps change of pcm stream detector*/
    if (livesrc_parsers_.pcm_stream_detect) {
        pad = gst_element_get_static_pad(livesrc_parsers_.pcm_stream_detect, "src");
        gst_pad_add_probe(pad,
            (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
            PCMStreamDetectPadProbeCallback, this, NULL);
        gst_object_unref(pad);
    }
    /* Attach a pad-added and a pad-probe callback to monitor the change in the caps of decodebin */
    if (livesrc_decoders_.decbin != NULL) {
        g_signal_connect(livesrc_decoders_.decbin, "pad-added",
            G_CALLBACK(EncodedStreamDecodebinPadAddedCb), this);
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    /* Attach probe to monitor caps change of Melod post proc Bin*/
    if(is_live_src_){
        if (melod_postproc_bin_) {
            pad = gst_element_get_static_pad(melod_postproc_bin_, "sink");
            gst_pad_add_probe(pad,
                (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
                MelodBinPadProbeCallback, this, NULL);
            gst_object_unref(pad);
        }
    }
#endif
}

void MediaPlayerPrivate::EncodedStreamDecodebinPadAddedCb(
    GstElement *element, GstPad *pad, gpointer user_data) {
    ADK_LOG_INFO(LOGTAG " %s: In pad-added callback \n", __func__);
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);
    GstCaps *caps;
    const GstStructure *s;
    const GValue *val = NULL;
    const gchar *name = NULL;
    const gchar *plugin_name = NULL;
    GstStateChangeReturn state;
    GstElement *sink;

    caps = gst_pad_get_current_caps(pad);
    priv->caps_ = caps;
    ADK_LOG_DEBUG(LOGTAG "Caps in %s is: %s", __func__, gst_caps_to_string(priv->caps_));
    s = gst_caps_get_structure(caps, 0);
    /* get rate, channels to be used for decoder properties */
    val = gst_structure_get_value(s, "rate");
    if (val)
        priv->sample_rate_ = g_value_get_int(val);
    val = gst_structure_get_value(s, "channels");
    if (val)
        priv->channel_count_ = g_value_get_int(val);

#ifdef DUALMONO_ENABLED
    /* Remember the name of the pad added to the decodebin element.
     * Currently used in case of dual mono feature only. */
    priv->dual_mono_info_.decbin_pad_name = gst_pad_get_name(pad);

    /* Sending the Dual Mono Siganl only when the channel count from decoder
     * is "2" and also the audio parser has send the "isDualMono" signal.
     *
     * if not then the signal will be sent even for streams which has channel
     * count other than "2" as well. - Which is not the requirement for
     * Dual Mono FR. */
    if ((DUAL_MONO_CHANNEL_CONF_SUPPORT == priv->channel_count_)
            && (TRUE == priv->dual_mono_info_.is_current_stream_dual_mono)) {
        priv->SendMessageSignal(MediaPlayer::MessageSignal::DUALMONO, TRUE, "INVALID");
    } else {
        /* Resetting the flag so that the Get/Set for Channel configuration
         * should not be supported if stream being played is not a Dual Mono. */
        priv->dual_mono_info_.is_current_stream_dual_mono = FALSE;
    }
#endif /* DUALMONO_ENABLED */

    g_object_get(G_OBJECT(element), "name", &name, NULL);
    std::unique_ptr<const gchar, gcharFree> name_ptr {name};
#ifdef MELOD_DOLBY_PP_PLUGINS
    priv->disable_drc_ = false;
#endif
    if (priv->LinkSink(element) < 0) {
        ADK_LOG_ERROR(LOGTAG "Could not link sink to the pipeline");
        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
        return;
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT,
        "The number of elements in pipeline are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(priv->pipeline_)));
    ADK_LOG_INFO(LOGTAG " The number of elements in pipeline are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(priv->pipeline_)));
#ifdef MELOD_DOLBY_PP_PLUGINS
    if(priv->plugin_vector_.size() > 0){
        for (auto it = priv->plugin_vector_.begin(); it != priv->plugin_vector_.end(); ++it) {
            g_object_get(*it, "name", &plugin_name, NULL);
            state = gst_element_set_state(*it, GST_STATE_PLAYING);
            if (state == GST_STATE_CHANGE_FAILURE) {
                ADK_LOG_ERROR(LOGTAG " %s Setting to playing state failed \n", plugin_name);
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return;
            }
        }
    }
    if(!priv->disable_drc_ || priv->is_melod_bm_present_) {
        if(priv->is_dap_enabled_){
            state = gst_element_set_state(priv->melod_audioconvert_bm_, GST_STATE_PLAYING);
            if (state == GST_STATE_CHANGE_FAILURE) {
                ADK_LOG_ERROR(LOGTAG "Bass management audioconvert Setting to playing state failed \n");
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return;
            }
            ADK_LOG_INFO(LOGTAG " Bass management audioconvert Setting to playing state successfull\n");
            state = gst_element_set_state(priv->melod_capsfilter_bm_, GST_STATE_PLAYING);
            if (state == GST_STATE_CHANGE_FAILURE) {
                ADK_LOG_ERROR(LOGTAG "bm_capsfilter Setting to playing state failed \n");
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return;
            }
            ADK_LOG_INFO(LOGTAG " bm_capsfilter  Setting to playing state successfull\n");
            state = gst_element_set_state(priv->melod_bassmanagement_, GST_STATE_PLAYING);
            if (state == GST_STATE_CHANGE_FAILURE) {
                ADK_LOG_ERROR(LOGTAG "Melod Bassmanagement Setting to playing state failed \n");
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return;
            }
            ADK_LOG_INFO(LOGTAG " Melod Bassmanagement  Setting to playing state successfull\n");
        } else {
            gst_element_sync_state_with_parent(priv->melod_postproc_bin_);
        }
    }
#endif
    state = gst_element_set_state(GST_ELEMENT(priv->pulsedirectsink_), GST_STATE_PLAYING);
    if(state == GST_STATE_CHANGE_FAILURE){
        ADK_LOG_ERROR(LOGTAG " sink Setting to playing state failed \n");
        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
        return;
    }
}
#ifdef MELOD_DOLBY_PP_PLUGINS
GstPadProbeReturn  MediaPlayerPrivate::MelodFlushProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data){
        ADK_LOG_INFO(LOGTAG "In DRC pad probe callback\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "In DRC pad probe callback\n");
        auto priv = static_cast<MediaPlayerPrivate *>(user_data);
        GstEvent *event = NULL;
        const GstStructure *event_structure = NULL;
        GstEventType event_type;

        event = gst_pad_probe_info_get_event(info);
        switch(GST_EVENT_TYPE (event)){
            case GST_EVENT_FLUSH_STOP:
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "Flush stop event is received\n");
                priv->MelodInit();
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "All melod plugins are re-initialized again now\n");
                return GST_PAD_PROBE_PASS;
            default:
                return GST_PAD_PROBE_PASS;
        }
}

GstPadProbeReturn MediaPlayerPrivate::MelodBinPadProbeCallback(
    GstPad *pad, GstPadProbeInfo *info, gpointer user_data){
    ADK_LOG_DEBUG(LOGTAG " IN Func %s\n", __func__);
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);

    GstEvent *event = NULL;
    const GstStructure *event_structure = NULL;
    GstStructure *s = NULL;
    const gchar *name = NULL;
    const gchar *plugin_name = NULL;
    GstCaps *caps = NULL;
    GstEventType event_type;
    const GValue *val = NULL;
    GstStateChangeReturn state;
    guint64 mask;

    event = gst_pad_probe_info_get_event(info);
    event_type = event->type;

    if(event)
        event_structure = gst_event_get_structure(event);

    if (gst_structure_has_name(event_structure, "discontinuity")) {
        ADK_LOG_INFO(LOGTAG "Pass stream discontinuity to pulsedirectsink from Melodbinprobe");
        GST_DEBUG_OBJECT (priv->pipeline_, "Pass stream discontinuity to pulsedirectsink from Melodbinprobe");
        priv->MelodInit();
        ADK_LOG_INFO(LOGTAG " All melod plugins are initialized again\n");
        GST_DEBUG_OBJECT (priv->pipeline_, " All melod plugins are initialized again\n");
        return GST_PAD_PROBE_PASS;
    }

    switch (event_type) {
        case GST_EVENT_CAPS:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "melod_postproc_bin pad is blocked now");
            ADK_LOG_INFO(LOGTAG "melod_postproc_bin  pad is blocked now");
            ADK_LOG_DEBUG(LOGTAG "%s: The channel count before updation is %d\n", __func__, priv->channel_count_);
            ADK_LOG_DEBUG(LOGTAG "%s: The channel mask before updation is %0x\n", __func__, priv->channel_mask_);
            ADK_LOG_DEBUG(LOGTAG "%s: The sample rate before updation is %d\n", __func__, priv->sample_rate_);

            /* Parsing the caps */
            gst_event_parse_caps(event, &caps);
            priv->caps_ = caps;
            s = gst_caps_get_structure(caps, 0);
            val = gst_structure_get_value(s, "rate");
            if (val)
                priv->sample_rate_ = g_value_get_int(val);
            val = gst_structure_get_value(s, "channels");
            if (val)
                priv->channel_count_ = g_value_get_int(val);
             val = gst_structure_get_value(s, "format");
            if (val){
                g_print("The format now is %s\n", priv->format_);
                priv->format_ = g_value_get_string(val);
            }
            gst_structure_get (s, "channel-mask", GST_TYPE_BITMASK, &mask, NULL);
            ADK_LOG_INFO(LOGTAG " channel mask from caps is  %0x\n", mask);
            priv->channel_mask_ = mask;
            ADK_LOG_DEBUG(LOGTAG "%s: The channel mask  after updation is %0x\n", __func__, priv->channel_mask_);
            ADK_LOG_DEBUG(LOGTAG "%s: The sample rate after updation is %d\n", __func__, priv->sample_rate_);
            ADK_LOG_DEBUG(LOGTAG "%s: The channel count after updation is %d\n", __func__, priv->channel_count_);
            priv->MelodLink();
            ADK_LOG_DEBUG(LOGTAG " Unblocking melobin pad probe\n");
            gst_element_sync_state_with_parent(priv->melod_postproc_bin_);
            return GST_PAD_PROBE_PASS;
        default:
            return GST_PAD_PROBE_PASS;
    }
}
#endif
GstPadProbeReturn MediaPlayerPrivate::StreamDetectPadProbeCallback(
    GstPad *pad, GstPadProbeInfo *info, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);
    GstEvent *event;
    GstCaps *caps;
    GstStructure *s;
    const GstStructure *structure = NULL;
    GstElement *decoder;
    const gchar *name;
    const gchar *ele_name;
    const gchar *decoder_name;
    GstStateChangeReturn state;
    gboolean drop = FALSE;

    if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_DATA(info))
        == GST_EVENT_CUSTOM_DOWNSTREAM) {
        event = gst_pad_probe_info_get_event(info);
        if (event)
            structure = gst_event_get_structure(event);

        if (!structure)
            return GST_PAD_PROBE_DROP;

        if (gst_structure_has_name(structure, "pauseframes")
            && priv->pause_frames_ == FALSE) {
            /* send signal to client on pause frames first time */
            priv->SendMessageSignal(MediaPlayer::MessageSignal::PAUSE_BURST, FALSE, "INVALID");
            priv->pause_frames_ = TRUE;
        }
        if (gst_structure_has_name(structure, "discontinuity")) {
            GST_DEBUG_OBJECT (priv->pipeline_, "Pass stream discontinuity to pulsedirectsink");
            ADK_LOG_INFO(LOGTAG " Pass stream discontinuity to pulsedirectsink");
            return GST_PAD_PROBE_PASS;
        }
        if (gst_structure_has_name(structure, "unknown")
            && priv->stream_type_unknown_ == FALSE) {
            priv->stream_type_unknown_ = TRUE;

            /* Switch to PCM path */
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "UNKNOWN --> PCM");
            ADK_LOG_INFO(LOGTAG "UNKNOWN --> PCM");

            /* Caps to handle unknown stream, which will be treated as pcm */
            GstCaps *pcmcaps = gst_caps_new_simple("audio/x-raw", "format",
                G_TYPE_STRING, "S16LE", "layout", G_TYPE_STRING, "interleaved", "rate",
                G_TYPE_INT, 44100, "channels", G_TYPE_INT, 2, NULL);

            /* Check if the stream parser is present before removing it */
            if (gst_bin_get_by_name(
                    GST_BIN(priv->pipeline_), "iec61937parser")) {
                GST_DEBUG_OBJECT(priv->pipeline_, "removing %" GST_PTR_FORMAT,
                    priv->livesrc_parsers_.stream_detect);
                ADK_LOG_INFO(LOGTAG
                    "removing dolby stream detect from pipeline");
                gst_element_set_state(priv->livesrc_parsers_.stream_detect, GST_STATE_NULL);
                gst_bin_remove(GST_BIN(priv->pipeline_),
                    priv->livesrc_parsers_.stream_detect);
                priv->bin_ele_stacks_.pipeline_stack.pop();
            } else {
                ADK_LOG_WARNING(LOGTAG "Stream parser is not found in the  pipeline");
                GST_CAT_DEBUG(GST_CAT_DEFAULT,
                    "Stream parser is not found in the  pipeline");
            }

            /* Set pcm caps for unknown stream  */
            g_object_set(G_OBJECT(priv->livesrc_parsers_.capsfilter),
                "caps", pcmcaps, NULL);

            GST_DEBUG_OBJECT(priv->pipeline_, "adding %" GST_PTR_FORMAT,
                priv->livesrc_parsers_.pcm_stream_detect);
            ADK_LOG_INFO(LOGTAG "adding pcm_stream_detect parser to pipeline");
            gst_bin_add(GST_BIN(priv->pipeline_),
                priv->livesrc_parsers_.pcm_stream_detect);

            ADK_LOG_INFO(LOGTAG "Linking capsfilter->pcm_stream-detect parser");
            GST_DEBUG_OBJECT(priv->pipeline_,
                "linking..capsfilter->pcm_stream_detect");
            if (!gst_element_link(priv->livesrc_parsers_.capsfilter,
                    priv->livesrc_parsers_.pcm_stream_detect)) {
                ADK_LOG_ERROR(LOGTAG
                    "Could not link capsfilter to pcm_stream_detect");
                g_printerr("Could not link capsfilter to pcm_stream_detect\n");
                return GST_PAD_PROBE_DROP;
            }

            gst_element_set_state(
                GST_ELEMENT(priv->pipeline_), GST_STATE_PLAYING);
            gst_element_set_state(
                priv->livesrc_parsers_.pcm_stream_detect, GST_STATE_PLAYING);
            priv->cur_stream_type_ = GST_STREAM_TYPE_PCM;
        }

        return GST_PAD_PROBE_DROP;
    }

    /* Check for caps event */
    if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_DATA(info)) != GST_EVENT_CAPS)
        return GST_PAD_PROBE_PASS;

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "iec61937parser pad is blocked now");
    ADK_LOG_INFO(LOGTAG "iec61937parser pad is blocked now");
    ADK_LOG_INFO(LOGTAG "%s: locking pipeline mutex", __func__);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: locking pipeline mutex", __func__);
    // Trying to acquire lock
    // If it fails to acquire lock then it might be processing the Device Remove so dropping the event
    // If it acquires the lock then
    // -- on successful return of the event, GST_PAD_PROBE_PASS, don't unlock. It will be unlocked
    //        at pulsedirectsink probe callback on caps event.
    // -- on failure return of the event, GST_PAD_PROBE_DROP, unlock the mutex.
    if (priv->pipeline_mutex_.try_lock()) {
        ADK_LOG_INFO(LOGTAG "%s: locked pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: locked pipeline mutex", __func__);
    } else {
        ADK_LOG_ERROR(LOGTAG "%s: not able to lock pipeline mutex", __func__);
        GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: not able to lock pipeline mutex", __func__);
        return GST_PAD_PROBE_DROP;
    }
    priv->pause_frames_ = FALSE;
    priv->cur_stream_type_ = GST_STREAM_TYPE_ENCODED;
    priv->stream_type_unknown_ = FALSE;

    /* Get caps */
    event = gst_pad_probe_info_get_event(info);
    gst_event_parse_caps(event, &caps);
    s = gst_caps_get_structure(caps, 0);
    name = gst_structure_get_name(s);
    g_assert(name);

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "iec61937parser got new caps - %s\n", name);
    ADK_LOG_INFO(LOGTAG "iec61937parser got new caps - %s\n", name);

 #ifdef MELOD_DOLBY_PP_PLUGINS
    if (strcmp(name, "audio/x-ac3") == 0) {
        ADK_LOG_INFO(LOGTAG "DD content is detected");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "DD content is detected");
        priv->new_codec_type_ = GST_CODEC_TYPE_DD;
        decoder = priv->livesrc_decoders_.ddpdec;
        priv->current_codec_ = "x-ac3";
        ADK_LOG_INFO(LOGTAG "iec61937parser got new caps - %s\n", priv->current_codec_.c_str());

    } else if (strcmp(name, "audio/x-eac3") == 0) {
        ADK_LOG_INFO(LOGTAG "DDP content is detected");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "DDP content is detected");
        priv->new_codec_type_ = GST_CODEC_TYPE_DDP;
        decoder = priv->livesrc_decoders_.ddpdec;
        priv->current_codec_ = "x-eac3";
        ADK_LOG_INFO(LOGTAG "iec61937parser got new caps - %s\n", priv->current_codec_.c_str());

    } else if (strcmp(name, "audio/x-mat") == 0) {
        ADK_LOG_INFO(LOGTAG "MAT content is detected");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "MAT content is detected");
        priv->new_codec_type_ = GST_CODEC_TYPE_MAT;
        decoder = priv->livesrc_decoders_.matdec;
        priv->current_codec_ = "x-mat";
        ADK_LOG_INFO(LOGTAG "iec61937parser got new caps - %s\n", priv->current_codec_.c_str());

    } else if (strcmp(name, "audio/x-dts") == 0) {
        ADK_LOG_INFO(LOGTAG "DTS content is detected");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "DTS content is detected");
        priv->new_codec_type_ = GST_CODEC_TYPE_DTSX;
        decoder = priv->livesrc_decoders_.dtsxdec;
        priv->current_codec_ = "x-dts";
        ADK_LOG_INFO(LOGTAG "iec61937parser got new caps - %s\n", priv->current_codec_.c_str());

    } else
#endif
    if (strcmp(name, "audio/mpeg") == 0) {
        int version = 0;
        gst_structure_get_int(s, "mpegversion", &version);
        if (version == 1) {
            priv->new_codec_type_ = GST_CODEC_TYPE_MP3;
            ADK_LOG_INFO(LOGTAG "MP3 content is detected");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "MP3 content is detected");
        } else {
            ADK_LOG_INFO(LOGTAG "AAC content is detected");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "AAC content is detected");
            priv->new_codec_type_ = GST_CODEC_TYPE_AAC;
            priv->current_codec_ = "Others";
        }
        decoder = priv->livesrc_decoders_.decbin;

    } else if (strcmp(name, "audio/x-wma") == 0) {
        ADK_LOG_INFO(LOGTAG "WMA content is detected");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "WMA content is detected");
        priv->new_codec_type_ = GST_CODEC_TYPE_WMA;
        decoder = priv->livesrc_decoders_.decbin;

    } else if (strcmp(name, "audio/x-raw") == 0) {
        priv->new_codec_type_ = GST_CODEC_TYPE_ALS;
        ADK_LOG_INFO(LOGTAG "ALS content is detected");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "ALS content is detected");
        decoder = priv->livesrc_decoders_.decbin;
    }

    if((priv->cur_codec_type_  != priv->new_codec_type_) && (priv->cur_codec_type_ != GST_CODEC_TYPE_UNKNOWN)){
        ADK_LOG_DEBUG(LOGTAG " The codec has been changed now\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " The codec has been changed now\n");
        while(!priv->bin_ele_stacks_.pipeline_stack.empty()){
            auto ele = priv->bin_ele_stacks_.pipeline_stack.top();
            g_object_get(G_OBJECT(ele), "name", &ele_name, NULL);
            std::unique_ptr<const gchar, gcharFree> ele_ptr {ele_name};
            if(strcmp(ele_name, "iec61937parser") == 0){
                break;
            }
            state = gst_element_set_state(ele, GST_STATE_NULL);
            if(state == GST_STATE_CHANGE_FAILURE){
                ADK_LOG_ERROR(LOGTAG " %s setting to NULL state failed \n",ele_name);
                GST_CAT_ERROR(GST_CAT_DEFAULT, " %s setting to NULL state failed \n",ele_name);
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return GST_PAD_PROBE_DROP;
            }
            priv->bin_ele_stacks_.pipeline_stack.pop();
            gst_object_ref(G_OBJECT(ele));
            if (!gst_bin_remove(GST_BIN(priv->pipeline_), ele)) {
                GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't remove %s from pipeline\n", ele_name);
                ADK_LOG_ERROR(LOGTAG " couldn't remove %s from pipeline\n", ele_name);
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return GST_PAD_PROBE_DROP;
            } else {
                GST_CAT_DEBUG(GST_CAT_DEFAULT, " removed %s from pipeline\n", ele_name);
                ADK_LOG_INFO(LOGTAG " removed %s from pipeline\n", ele_name);
            }
        }
        ADK_LOG_INFO(LOGTAG " size of PP plugin vector before removal is %d\n", priv->plugin_vector_.size());
        auto it = priv->plugin_vector_.begin();
        while (it != priv->plugin_vector_.end()) {
            it = priv->plugin_vector_.erase(it);
        }
        ADK_LOG_INFO(LOGTAG " size of PP plugin vector after removal is %d\n", priv->plugin_vector_.size());
    }
    priv->cur_codec_type_ = priv->new_codec_type_;
    g_object_get(G_OBJECT(decoder), "drop", &drop, NULL);
    if (drop || !decoder) {
        ADK_LOG_INFO(LOGTAG "%s: The required decoder element is not present,"
            "unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: The required decoder element is not present,"
            "unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
        return GST_PAD_PROBE_DROP;
    }

    g_object_get(G_OBJECT(decoder), "name", &decoder_name, NULL);
    std::unique_ptr<const gchar, gcharFree> decoder_ptr {decoder_name};
    ADK_LOG_INFO(LOGTAG "decoder used is %s\n", decoder_name);

    GST_DEBUG_OBJECT(priv->pipeline_, "adding %" GST_PTR_FORMAT, decoder);
    if (!gst_bin_add(GST_BIN(priv->pipeline_), decoder)) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add %s decoder to pipeline\n", decoder_name);
        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
        return GST_PAD_PROBE_DROP;
    } else {
        priv->bin_ele_stacks_.pipeline_stack.push(decoder);
        ADK_LOG_INFO(LOGTAG "added %s to pipeline\n", decoder_name);
    }

    GST_DEBUG_OBJECT(priv->pipeline_, "linking.. streamparser->%s", decoder_name);
    ADK_LOG_INFO(LOGTAG "linking.. streamparser->%s\n", decoder_name);
    if (!gst_element_link(priv->livesrc_parsers_.stream_detect, decoder)) {
        ADK_LOG_INFO(LOGTAG "Could not link stream parser to %s \n", decoder_name);
        GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link stream parser to %s\n", decoder_name);
        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
        return GST_PAD_PROBE_DROP;
    } else {
        ADK_LOG_INFO(LOGTAG "linked stream parser to %s deocder\n", decoder_name);
    }

    if (strcmp(decoder_name, "decodebin") == 0) {
        // Further pipeline will be formed in the pad-added callback
        ADK_LOG_INFO(LOGTAG " The decoder used is decoderbin, setting pipeline to playing state\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "unblocking iec61937parser blocked pad");
        ADK_LOG_INFO(LOGTAG "unblocking iec61937parser blocked pad\n");
        state = gst_element_set_state(GST_ELEMENT(decoder), GST_STATE_PLAYING);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "state change of pipeline is %d\n", state);
        ADK_LOG_INFO(LOGTAG "state change of pipeline is %d\n", state);
        if (state == GST_STATE_CHANGE_FAILURE) {
        ADK_LOG_ERROR(LOGTAG "decoder Setting to playing state failed \n");
            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
            priv->pipeline_mutex_.unlock();
            return GST_PAD_PROBE_DROP;
        }
        return GST_PAD_PROBE_PASS;
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    if (priv->cur_codec_type_ == GST_CODEC_TYPE_MAT) {
        GST_DEBUG_OBJECT(priv->pipeline_, "adding %" GST_PTR_FORMAT, priv->livesrc_decoders_.thdec);
        ADK_LOG_INFO(LOGTAG "mat + thd : adding thdec to pipeline\n");
        if (!gst_bin_add(GST_BIN(priv->pipeline_), priv->livesrc_decoders_.thdec)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add thdec decoder to pipeline\n");
            ADK_LOG_ERROR(LOGTAG "couldn't add thdec decoder to pipeline\n");
            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
            priv->pipeline_mutex_.unlock();
            return GST_PAD_PROBE_DROP;
        } else {
            priv->bin_ele_stacks_.pipeline_stack.push(priv->livesrc_decoders_.thdec);
            ADK_LOG_INFO(LOGTAG "added thdec to pipeline\n");
        }

        GST_DEBUG_OBJECT(priv->pipeline_, "linking.. %s -> thdec", decoder_name);
        ADK_LOG_INFO(LOGTAG "linking.. %s -> thdec", decoder_name);
        if (!gst_element_link(decoder, priv->livesrc_decoders_.thdec)) {
            ADK_LOG_INFO(LOGTAG "Could not link %s to thdec\n", decoder_name);
            GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not %s to thdec\n", decoder_name);
            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
            priv->pipeline_mutex_.unlock();
            return GST_PAD_PROBE_DROP;
        } else {
            ADK_LOG_INFO(LOGTAG "linked  %s deocder to thdec\n", decoder_name);
        }

        decoder = priv->livesrc_decoders_.thdec;
        g_object_get(G_OBJECT(priv->livesrc_decoders_.thdec), "name", &decoder_name, NULL);
        decoder_ptr.reset(decoder_name);
        ADK_LOG_INFO(LOGTAG "now decoder is %s\n", decoder_name);
    }

    if (priv->cur_codec_type_ == GST_CODEC_TYPE_DTSX) {
        ADK_LOG_INFO(LOGTAG "Virtualx PP is to be applied\n");
        if (priv->CreateVirtualxPPBin(decoder) < 0) {
            ADK_LOG_ERROR(LOGTAG "couldn't create virtualx pp elements\n");
            if (priv->LinkMelodBin(decoder) < 0) {
                ADK_LOG_ERROR(LOGTAG "Couldn't  add and link melodbin\n");
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return GST_PAD_PROBE_DROP;
            }
            ADK_LOG_INFO(LOGTAG "Added and Linked melodbin to pipeline\n");
        }
    } else {
        ADK_LOG_INFO(LOGTAG "DAP PP is to be applied\n");
        if (priv->CreateDolbyPPBin(decoder) < 0) {
            ADK_LOG_ERROR(LOGTAG "couldn't create dolby pp elements\n");
            if (priv->LinkMelodBin(decoder) < 0) {
                ADK_LOG_ERROR(LOGTAG "Couldn't  add and link melodbin\n");
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return GST_PAD_PROBE_DROP;
            }
            ADK_LOG_INFO(LOGTAG "Added and Linked melodbin to pipeline\n");
        }
    }
#endif
    GST_CAT_DEBUG(GST_CAT_DEFAULT,
        "The number of elements in pipeline are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(priv->pipeline_)));
    ADK_LOG_INFO(LOGTAG " The number of elements in pipeline are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(priv->pipeline_)));
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "unblocking iec61937parser blocked pad");
    ADK_LOG_INFO(LOGTAG "unblocking iec61937parser blocked pad\n");
    state = gst_element_set_state(GST_ELEMENT(priv->pipeline_), GST_STATE_PLAYING);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "state change of pipeline is %d\n", state);
    ADK_LOG_INFO(LOGTAG "state change of pipeline is %d\n", state);
    if (state == GST_STATE_CHANGE_FAILURE) {
        ADK_LOG_ERROR(LOGTAG "pipeline Setting to playing state failed \n");
        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
        return GST_PAD_PROBE_DROP;
    }
    return GST_PAD_PROBE_PASS;
}

GstPadProbeReturn MediaPlayerPrivate::PCMStreamDetectPadProbeCallback(
    GstPad *pad, GstPadProbeInfo *info, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);
    GstEvent *event = NULL;
    const GstStructure *event_structure = NULL;
    GstStructure *s = NULL;
    const gchar *name = NULL;
    const gchar *plugin_name = NULL;
    std::unique_ptr<const gchar, gcharFree> plugin_name_ptr;
    GstCaps *caps = NULL;
    GstEventType event_type;
    const GValue *val = NULL;
    GstStateChangeReturn state;
    guint64 mask;
    gst_stream_type_t next_pcm_decoded_stream_type = GST_STREAM_TYPE_ERROR;

    event = gst_pad_probe_info_get_event(info);
    event_type = event->type;

    switch (event_type) {
        case GST_EVENT_CAPS:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "pcmdetector pad is blocked now");
            ADK_LOG_INFO(LOGTAG "pcmdetector pad is blocked now");

            ADK_LOG_DEBUG("The channel count before updation is %d\n", priv->channel_count_);
            ADK_LOG_DEBUG("The channel mask before updation is %0x\n", priv->channel_mask_);
            ADK_LOG_INFO(LOGTAG "%s: locking pipeline mutex", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: locking pipeline mutex", __func__);
            // Trying to acquire lock
            // If it fails to acquire lock then it might be processing the Device Remove so dropping the event
            // If it acquires the lock then
            // -- on successful return of the event, GST_PAD_PROBE_PASS, don't unlock. It will be unlocked
            //        at pulsedirectsink probe callback on caps event.
            // -- on failure return of the event, GST_PAD_PROBE_DROP, unlock the mutex.
            if (priv->pipeline_mutex_.try_lock()) {
                ADK_LOG_INFO(LOGTAG "%s: locked pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: locked pipeline mutex", __func__);
            } else {
                ADK_LOG_ERROR(LOGTAG "%s: not able to lock pipeline mutex", __func__);
                GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: not able to lock pipeline mutex", __func__);
                return GST_PAD_PROBE_DROP;
            }

            /* Parse caps */
            gst_event_parse_caps(event, &caps);
            priv->caps_ = caps;
            s = gst_caps_get_structure(caps, 0);
            name = gst_structure_get_name(s);
            g_assert(name);

            val = gst_structure_get_value(s, "rate");
            if (val)
                priv->sample_rate_ = g_value_get_int(val);
            val = gst_structure_get_value(s, "channels");
            if (val)
                priv->channel_count_ = g_value_get_int(val);
             val = gst_structure_get_value(s, "format");
            if (val){
                g_print("The format now is %s\n", priv->format_);
                priv->format_ = g_value_get_string(val);
            }
            gst_structure_get (s, "channel-mask", GST_TYPE_BITMASK, &mask, NULL);
            g_print("Channel mask from caps is %0x\n",mask);
            priv->channel_mask_ = mask;

            ADK_LOG_DEBUG("%s: The channel mask after updation is %0x\n", __func__, priv->channel_mask_);
            ADK_LOG_DEBUG("%s: The channel count after updation is %d\n", __func__, priv->channel_count_);
#ifdef MELOD_DOLBY_PP_PLUGINS
            g_print("%s:%d IS DRC present:%d\n", __func__,  __LINE__, priv->disable_drc_);
#endif
            GST_CAT_DEBUG(
                GST_CAT_DEFAULT, "pcmdetector got new caps - %s\n", name);
            ADK_LOG_INFO(LOGTAG "pcmdetector got new caps - %s\n", name);

            if(!g_strcmp0(name, "audio/x-dts")){
                next_pcm_decoded_stream_type = GST_STREAM_TYPE_DTS_CD;
            } else if(!g_strcmp0(name, "audio/x-raw")){
                next_pcm_decoded_stream_type = GST_STREAM_TYPE_PCM;
            }

            if((priv->cur_pcm_decoded_stream_type_  != next_pcm_decoded_stream_type) &&
                ((priv->cur_pcm_decoded_stream_type_ != GST_STREAM_TYPE_ERROR))){
                gchar *ele_name;
                ADK_LOG_DEBUG(LOGTAG " The pcm stream has been changed now\n");
                GST_CAT_DEBUG(GST_CAT_DEFAULT, " The pcm stream has been changed now\n");
                while(!priv->bin_ele_stacks_.pipeline_stack.empty()){
                    auto ele = priv->bin_ele_stacks_.pipeline_stack.top();
                    g_object_get(G_OBJECT(ele), "name", &ele_name, NULL);
                    std::unique_ptr<const gchar, gcharFree> ele_ptr {ele_name};
                    if(strcmp(ele_name, "pcmdetector") == 0){
                        break;
                    }
                    state = gst_element_set_state(ele, GST_STATE_NULL);
                    if(state == GST_STATE_CHANGE_FAILURE){
                        ADK_LOG_ERROR(LOGTAG " %s setting to NULL state failed \n",ele_name);
                        GST_CAT_ERROR(GST_CAT_DEFAULT, " %s setting to NULL state failed \n",ele_name);
                        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                        priv->pipeline_mutex_.unlock();
                        return GST_PAD_PROBE_DROP;
                    }
                    priv->bin_ele_stacks_.pipeline_stack.pop();
                    gst_object_ref(G_OBJECT(ele));
                    if (!gst_bin_remove(GST_BIN(priv->pipeline_), ele)) {
                        GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't remove %s from pipeline\n", ele_name);
                        ADK_LOG_ERROR(LOGTAG " couldn't remove %s from pipeline\n", ele_name);
                        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                        priv->pipeline_mutex_.unlock();
                        return GST_PAD_PROBE_DROP;
                    } else {
                        GST_CAT_DEBUG(GST_CAT_DEFAULT, " removed %s from pipeline\n", ele_name);
                        ADK_LOG_INFO(LOGTAG " removed %s from pipeline\n", ele_name);
                    }
                }
                ADK_LOG_INFO(LOGTAG " size of PP plugin vector before removal is %d\n", priv->plugin_vector_.size());
                auto it = priv->plugin_vector_.begin();
                while (it != priv->plugin_vector_.end()) {
                    it = priv->plugin_vector_.erase(it);
                }
                ADK_LOG_INFO(LOGTAG " size of PP plugin vector after removal is %d\n", priv->plugin_vector_.size());
            }
            priv->cur_pcm_decoded_stream_type_ = next_pcm_decoded_stream_type;

#ifdef MELOD_DOLBY_PP_PLUGINS
            if(priv->cur_pcm_decoded_stream_type_ == GST_STREAM_TYPE_DTS_CD){
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "DTS CD type detected");
                ADK_LOG_INFO(LOGTAG "DTS CD type detected");
                gboolean drop = FALSE;
                g_object_get(G_OBJECT(priv->livesrc_decoders_.dtsxdec), "drop", &drop, NULL);
                if (drop) {
                    ADK_LOG_INFO(LOGTAG "%s: DTSX decoder is disabled, "
                        "unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                priv->cur_codec_type_ = GST_CODEC_TYPE_DTS_CD;
                priv->cur_stream_type_ = GST_STREAM_TYPE_DTS_CD;
                priv->current_codec_ = "x-dts";

                if (!priv->livesrc_decoders_.dtsxdec) {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT,
                        "Cannot decode DTS content. Decoder not available");
                    ADK_LOG_ERROR(LOGTAG "Decoder not available, cannot decode DTS content");
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                GST_DEBUG_OBJECT(priv->pipeline_, "adding %" GST_PTR_FORMAT, priv->livesrc_decoders_.dtsxdec);
                ADK_LOG_INFO(LOGTAG " adding dtsx decoder to pipeline\n");
                if (!gst_bin_add(GST_BIN(priv->pipeline_), priv->livesrc_decoders_.dtsxdec)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add dtsx decoder to pipeline\n");
                    ADK_LOG_ERROR(LOGTAG "couldn't add dtsx decoder to pipeline\n");
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                } else {
                    priv->bin_ele_stacks_.pipeline_stack.push(priv->livesrc_decoders_.dtsxdec);
                    ADK_LOG_INFO(LOGTAG "added dtsx decoder to pipeline\n");
                }

                GST_DEBUG_OBJECT(priv->pipeline_, "linking.. pcmstreamparser->dtsxdecoder");
                ADK_LOG_INFO(LOGTAG "linking.. streamparser->dtsxdecoder\n");
                if (!gst_element_link(priv->livesrc_parsers_.pcm_stream_detect, priv->livesrc_decoders_.dtsxdec)) {
                    ADK_LOG_INFO(LOGTAG "Could not link stream parser to dtsxdecoder \n");
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link stream parser to dtsxdecoder\n");
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                } else {
                    ADK_LOG_INFO(LOGTAG "linked pcm stream parser to dtsxdeocder\n");
                }

                ADK_LOG_INFO(LOGTAG " PP is to be applied now\n");
                if (priv->CreateVirtualxPPBin(priv->livesrc_decoders_.dtsxdec) < 0) {
                    ADK_LOG_ERROR(LOGTAG "couldn't create virtualx pp elements\n");
                    if (priv->LinkMelodBin(priv->livesrc_decoders_.dtsxdec) < 0) {
                        ADK_LOG_ERROR(LOGTAG "Couldn't  add and link melodBin plugins\n");
                        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                        priv->pipeline_mutex_.unlock();
                        return GST_PAD_PROBE_DROP;
                    }
                    ADK_LOG_INFO(LOGTAG "Added and Linked DRC plugins to pipeline\n");
                }

                GST_CAT_DEBUG(
                    GST_CAT_DEFAULT, "unblocking pcmdetector blocked pad");
                ADK_LOG_INFO(LOGTAG "unblocking pcmdetector blocked pad");
                state = gst_element_set_state(
                    GST_ELEMENT(priv->pipeline_), GST_STATE_PLAYING);
                if(state == GST_STATE_CHANGE_FAILURE){
                    ADK_LOG_ERROR(LOGTAG " pipeline setting to PLAYING state failed \n");
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "pipeline setting to PLAYING state failed \n");
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                return GST_PAD_PROBE_PASS;

            } else
#endif
            if(priv->cur_pcm_decoded_stream_type_ == GST_STREAM_TYPE_PCM) {
#ifdef MELOD_DOLBY_PP_PLUGINS
                g_print("%s:%d IS DRC present:%d\n", __func__,  __LINE__, priv->disable_drc_);
#endif
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "PCM type detected, No need of any decoders");
                ADK_LOG_INFO(LOGTAG "PCM type detected, No need of any decoders");
                priv->cur_stream_type_ = GST_STREAM_TYPE_PCM;
                priv->current_stream_format_ = STREAM_FORMAT_PCM;
                priv->current_codec_ = "Others";
#ifdef MELOD_DOLBY_PP_PLUGINS
                priv->disable_drc_ = false;
#endif

                if (priv->LinkSink(priv->livesrc_parsers_.pcm_stream_detect) < 0) {
                    ADK_LOG_ERROR(LOGTAG "Could not link sink to the pipeline");
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                ADK_LOG_INFO(LOGTAG "unblocking pcmdetector blocked pad");
#ifdef MELOD_DOLBY_PP_PLUGINS
                g_print("%s:%d Is DRc disabled:%d\n", __func__,  __LINE__, priv->disable_drc_);
#endif
                if(priv->plugin_vector_.size() > 0){
                    for (auto it = priv->plugin_vector_.begin(); it != priv->plugin_vector_.end(); ++it) {
                        g_object_get(*it, "name", &plugin_name, NULL);
                        plugin_name_ptr.reset(plugin_name);
                        state = gst_element_set_state(*it, GST_STATE_PLAYING);
                        if (state == GST_STATE_CHANGE_FAILURE) {
                            ADK_LOG_ERROR(LOGTAG " %s Setting to playing state failed \n", plugin_name);
                            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                            priv->pipeline_mutex_.unlock();
                            return GST_PAD_PROBE_DROP;
                        }
                    }
                }

#ifdef MELOD_DOLBY_PP_PLUGINS
                if(!priv->disable_drc_ || priv->is_melod_bm_present_) {
                    if(priv->is_dap_enabled_){
                        state = gst_element_set_state(priv->melod_audioconvert_bm_, GST_STATE_PLAYING);
                        if (state == GST_STATE_CHANGE_FAILURE) {
                            ADK_LOG_ERROR(LOGTAG "Bass management audioconvert Setting to playing state failed \n");
                            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                            priv->pipeline_mutex_.unlock();
                            return GST_PAD_PROBE_DROP;
                        }
                        ADK_LOG_INFO(LOGTAG " Bass management audioconvert Setting to playing state successfull\n");
                        state = gst_element_set_state(priv->melod_capsfilter_bm_, GST_STATE_PLAYING);
                        if (state == GST_STATE_CHANGE_FAILURE) {
                            ADK_LOG_ERROR(LOGTAG "bm_capsfilter Setting to playing state failed \n");
                            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                            priv->pipeline_mutex_.unlock();
                            return GST_PAD_PROBE_DROP;
                        }
                        ADK_LOG_INFO(LOGTAG " bm_capsfilter  Setting to playing state successfull\n");
                        state = gst_element_set_state(priv->melod_bassmanagement_, GST_STATE_PLAYING);
                        if (state == GST_STATE_CHANGE_FAILURE) {
                            ADK_LOG_ERROR(LOGTAG "Melod Bassmanagement Setting to playing state failed \n");
                            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                            priv->pipeline_mutex_.unlock();
                            return GST_PAD_PROBE_DROP;
                        }
                        ADK_LOG_INFO(LOGTAG " Melod Bassmanagement  Setting to playing state successfull\n");
                    } else {
                        gst_element_sync_state_with_parent(priv->melod_postproc_bin_);
                    }
                }
#endif
                state = gst_element_set_state(GST_ELEMENT(priv->pulsedirectsink_), GST_STATE_PLAYING);
                if(state == GST_STATE_CHANGE_FAILURE){
                    ADK_LOG_ERROR(LOGTAG " sink Setting to playing state failed \n");
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                return GST_PAD_PROBE_PASS;
            }

        case GST_EVENT_CUSTOM_DOWNSTREAM:
            event_structure = gst_event_get_structure(event);

            if (event_structure) {
                if (gst_structure_has_name(event_structure, "PCM-Zero")) {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "PCM-Zero");
                    ADK_LOG_INFO(LOGTAG "PCM-Zero");
                    priv->cur_stream_type_ = GST_STREAM_TYPE_PCM_ZERO;
                    // TBD call format change
                    priv->stream_type_changed(priv->cur_stream_type_, priv->cur_codec_type_);
                    return GST_PAD_PROBE_PASS;

                } else if (gst_structure_has_name(event_structure, "PCM")) {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "PCM");
                    ADK_LOG_INFO(LOGTAG "PCM");
                    priv->cur_stream_type_ = GST_STREAM_TYPE_PCM;
                    // TBD call format change
                    priv->stream_type_changed(priv->cur_stream_type_, priv->cur_codec_type_);

                } else if (gst_structure_has_name(event_structure, "unknown")) {
                    /* DTS CD decoder unable to recover. Switch back to PCM */
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "UNKNOWN --> PCM");
                    ADK_LOG_INFO(LOGTAG "UNKNOWN --> PCM");

                    /* No need to relink the pipeline, as PCM detector will set caps in the next frame */
                    priv->cur_stream_type_ = GST_STREAM_TYPE_PCM;
                    // TBD call format change
                    priv->stream_type_changed(priv->cur_stream_type_, priv->cur_codec_type_);

                } else if (gst_structure_has_name(event_structure, "encoded")) {
                    /* DTS CD decoder recovered. Continue the current pipeline */
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "UNKNOWN --> DTS CD");
                    ADK_LOG_INFO(LOGTAG "UNKNOWN --> DTS CD");
                    return GST_PAD_PROBE_PASS;
                }
            }
        default:
            return GST_PAD_PROBE_PASS;
    }
}

void MediaPlayerPrivate::SetupDelayProbe(GstElement *element) {
    gchar *elem_name = gst_element_get_name(element);
    ADK_LOG_DEBUG(LOGTAG " Installing delay probe on %s", elem_name);
    g_free(elem_name);
    GstPad *pad = gst_element_get_static_pad(element, "sink");
    gulong id = gst_pad_add_probe(pad,
        (GstPadProbeType)(GST_PAD_PROBE_TYPE_DATA_DOWNSTREAM),
        DelayPadProbeCallback, this, NULL);
    gst_object_unref(pad);

    ADK_LOG_DEBUG(LOGTAG " Installed delay probe #%lx", id);
}

// register pad probe callback at sink element to handle flush events
void MediaPlayerPrivate::SetupSinkFlushProbe(GstElement *element) {
    gchar *elem_name = gst_element_get_name(element);
    ADK_LOG_DEBUG(LOGTAG " Installing Flush probe on %s", elem_name);
    g_free(elem_name);
    GstPad *pad = gst_element_get_static_pad(element, "sink");
    gulong id = gst_pad_add_probe(pad,
        (GstPadProbeType)(GST_PAD_PROBE_TYPE_EVENT_FLUSH),
        SinkFlushPadProbeCallback, this, NULL);
    gst_object_unref(pad);
    ADK_LOG_DEBUG(LOGTAG "Installed Flush probe #%lx", id);
}

void MediaPlayerPrivate::UpdateLatencyMargin(int sample_rate){
    bool is_device_hdmi = false;
    const gchar *current_device_name = NULL;
    g_object_get(G_OBJECT(pulsedirectsrc_), "device", &current_device_name, NULL);
    std::unique_ptr<const gchar, gcharFree> current_device_name_ptr {current_device_name};
    ADK_LOG_INFO(LOGTAG "In fun %s: current device name is %s", __func__, current_device_name);
    if(current_device_name) {
        if (static_cast<std::string>(current_device_name).find("hdmi") != std::string::npos) {
            ADK_LOG_INFO(LOGTAG "The device is hdmi\n");
            is_device_hdmi = true;
        }
    }
    if(source_format_ == "S32LE" && sample_rate >= 176000 && current_stream_format_ == STREAM_FORMAT_PCM && is_device_hdmi) {
        ADK_LOG_INFO(LOGTAG "High latency margin needed\n");
        delay_fields.margin_high_needed = true;
    } else {
        ADK_LOG_INFO(LOGTAG "High latency margin is not needed\n");
    }
}

/* pad probe callback to handle flush events received at the sink
      element due to any upstream events in the pipeline */
GstPadProbeReturn MediaPlayerPrivate::SinkFlushPadProbeCallback([[maybe_unused]] GstPad *pad,
    [[maybe_unused]] GstPadProbeInfo *info, [[maybe_unused]] gpointer user_data) {
    ADK_LOG_INFO(LOGTAG "Received FLUSH event on Sink");
    if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_DATA(info)) == GST_EVENT_FLUSH_START)
        ADK_LOG_INFO(LOGTAG "Received FLUSH_START");
    if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_DATA(info)) == GST_EVENT_FLUSH_STOP)
        ADK_LOG_INFO(LOGTAG "Received FLUSH_STOP");
    return GST_PAD_PROBE_DROP;
}

GstPadProbeReturn MediaPlayerPrivate::DelayPadProbeCallback(
    [[maybe_unused]] GstPad *pad, [[maybe_unused]] GstPadProbeInfo *info, gpointer user_data) {
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);
    bool need_latency_update = false;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: received probe callback for type: 0x%08x (%d)",
        __func__, GST_PAD_PROBE_INFO_TYPE(info), GST_PAD_PROBE_INFO_TYPE(info));

    if ((GST_PAD_PROBE_INFO_TYPE(info) & GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM) != 0) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: received event %s", __func__, GST_EVENT_TYPE_NAME(GST_PAD_PROBE_INFO_DATA(info)));
        if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_DATA(info)) == GST_EVENT_CAPS) {
            // Format change, install a full probe and remove ourselves
            ADK_LOG_DEBUG(LOGTAG " Caps received, delay computation needed");
            priv->delay_fields.pipeline_delay_valid = false;
            priv->delay_fields.margin_high_needed = false;

            GstStructure *s = NULL;
            GstCaps *caps = NULL;
            const GValue *val = NULL;
            GstEvent *event = NULL;

            event = gst_pad_probe_info_get_event(info);
            gst_event_parse_caps(event, &caps);
            s = gst_caps_get_structure(caps, 0);
            val = gst_structure_get_value(s, "rate");
            if (val) {
                int sample_rate = g_value_get_int(val);
                priv->UpdateLatencyMargin(sample_rate);
                ADK_LOG_DEBUG(LOGTAG " margin_high_needed=%d, sample_rate=%d ",priv->delay_fields.margin_high_needed, sample_rate);
            }

            //Unlock pipeline mutex on caps event if TTPoffset computation is disabled,
            //which is currently in bt-manager Aptx AD case only.
            //For other cases, pipeline mutex is unlocked after TTPoffset calculation.
            if (!priv->enable_ttpoffset_computation_) {
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
            }
        } else if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_DATA(info)) == GST_EVENT_CUSTOM_DOWNSTREAM) {
            GstEvent *event = gst_pad_probe_info_get_event(info);
            if (!event) {
                ADK_LOG_WARNING(LOGTAG " %s: Invalid custom downstream event", __func__);
                return GST_PAD_PROBE_DROP;
            } else {
                const GstStructure *structure = gst_event_get_structure(event);
                if (!structure) {
                    ADK_LOG_WARNING(LOGTAG " %s: Invalid structure in custom downstream event", __func__);
                    return GST_PAD_PROBE_DROP;
                } else {
                    if (gst_structure_has_name(structure, "discontinuity")) {
                        GST_DEBUG_OBJECT (priv->pipeline_, "%s: Handled stream discontinuity", __func__);
                        ADK_LOG_INFO(LOGTAG " %s: Handled stream discontinuity", __func__);
                        need_latency_update = true;
                    }
                }
            }
        }
    } else if (!priv->delay_fields.pipeline_delay_valid) {
        // Packet => update the delay/latency then install a partial probe
        // to only monitor for format changes
        need_latency_update = true;
    }

    if (need_latency_update && priv->enable_ttpoffset_computation_) {
        priv->UpdatePipelineDelay();
        priv->delay_fields.pipeline_delay_valid = true;
        uint64_t total_delay = priv->GetTotalDelay();
        ADK_LOG_DEBUG(LOGTAG " Delay reported by Pipeline+Source: %" PRIu64, total_delay);
        uint64_t ttp_offset = priv->ComputeTTPOffset(total_delay, false);
        ADK_LOG_DEBUG(LOGTAG " Final TTP offset: %" PRIu64, ttp_offset);
        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
        priv->pipeline_mutex_.unlock();
    }

    return GST_PAD_PROBE_OK;
}

int MediaPlayerPrivate::AddDecoderToDecoderBin(
    GstElement *stream_parser, GstElement *element) {
    GstPad *srcpad;
    GstPad *sinkpad;
    GstPad *pad1;
    GstPad *pad2;
    gchar *name = NULL;
    gchar *parser_name = NULL;
    g_object_get(G_OBJECT(element), "name", &name, NULL);
    g_object_get(G_OBJECT(stream_parser), "name", &parser_name, NULL);

    /* ghost sink pad for decoder_bin */
    sinkpad = gst_element_get_static_pad(element, "sink");
    if (!sinkpad) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "failed to get static sink pad");
    }
    pad1 = gst_ghost_pad_new("sink", sinkpad);
    if (!pad1) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "failed to create ghost sink pad\n");
    }
    gst_pad_set_active(pad1, TRUE);
    if (!gst_element_add_pad(decoder_bin_, pad1)) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "Couldn't add ghost sink pad to bin");
    }
    gst_object_unref(sinkpad);

    ADK_LOG_INFO(LOGTAG "adding %s to decoder_bin", name);
    GST_DEBUG_OBJECT(decoder_bin_, "adding %s\n", name);
    if (!gst_bin_add(GST_BIN(decoder_bin_), element)) {
        ADK_LOG_ERROR(LOGTAG "couldn't add %s to decoder_bin\n", name);
        GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add %s to decoder_bin\n", name);
        return -1;
    }
    bin_ele_stacks_.decoder_bin_stack.push(element);

    if (strcmp(name, "matdec") == 0) {
        ADK_LOG_INFO(LOGTAG "adding thdec to decoder_bin");
        GST_DEBUG_OBJECT(decoder_bin_, "adding %" GST_PTR_FORMAT,
            livesrc_decoders_.thdec);
        gst_bin_add(GST_BIN(decoder_bin_), livesrc_decoders_.thdec);

        if (!gst_element_link_pads(element, "src",
                livesrc_decoders_.thdec, "sink")) {
            g_printerr("Could not link %s->thdec\n", name);
            GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link %s->thdec\n", name);
            ADK_LOG_ERROR(LOGTAG "Could not link %s->thdec", name);
            return -1;
        }
        bin_ele_stacks_.decoder_bin_stack.push(livesrc_decoders_.thdec);
        /* to get ghost src pad from thdec */
        element = livesrc_decoders_.thdec;
    }
    if (strcmp(name, "decodebin") != 0) {
        /* ghost src pad for decoder_bin from all decoders
            except decodebin*/
        srcpad = gst_element_get_static_pad(element, "src");
        if (!srcpad) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "failed to get static src pad");
        }
        pad2 = gst_ghost_pad_new("src", srcpad);
        if (!pad1) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "failed to create ghost src pad\n");
        }
        gst_pad_set_active(pad2, TRUE);
        if (!gst_element_add_pad(decoder_bin_, pad2)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "Couldn't add ghost src pad to decoder-bin");
        }
        gst_object_unref(srcpad);

        GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT, decoder_bin_);
        ADK_LOG_INFO(LOGTAG "adding decoder_bin to pipeline");
        if (!gst_bin_add(GST_BIN(pipeline_), decoder_bin_)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add decoder-bin to pipeline\n");
            ADK_LOG_ERROR(LOGTAG "couldn't add decoder-bin to pipeline\n");
            return -1;
        }
        bin_ele_stacks_.pipeline_stack.push(decoder_bin_);

        if (!gst_pad_is_linked(sinkpad)) {
            ADK_LOG_ERROR(LOGTAG "ghost sink pad is not linked\n");
        }
        if (!gst_pad_is_linked(srcpad)) {
            ADK_LOG_ERROR(LOGTAG "ghost src pad is not linked\n");
        }

        GST_DEBUG_OBJECT(pipeline_, "linking.. %s->decoder_bin_", parser_name);
        ADK_LOG_INFO(LOGTAG "linking.. %s->decoder_bin_", parser_name);
        if (!gst_element_link_pads(
                stream_parser, "src", decoder_bin_, "sink")) {
            ADK_LOG_ERROR(LOGTAG
                "Could not link %s->decoder_bin_",
                parser_name);
            g_printerr("Could not link %s->decoder_bin_", parser_name);
            return -1;
        }
    }
    return 0;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
int MediaPlayerPrivate::EnableAudioconvertForDapPostprocessing(GstElement *element){

    if (dolby_audio_convert_ && dolby_caps_filter_) {
        GST_DEBUG_OBJECT(pipeline_, "Enabling audio_convert before DAP postprocessing");
        ADK_LOG_DEBUG(LOGTAG "Enabling audio_convert before DAP postprocessing");
        gchar *caps_str_ = gst_caps_to_string(caps_);
        GST_DEBUG_OBJECT(pipeline_, "incoming caps: %s", caps_str_);
        ADK_LOG_DEBUG(LOGTAG "incoming caps: %s", caps_str_);
        g_free(caps_str_);

        GstCaps *new_caps = gst_caps_copy(caps_);
        if (!new_caps) {
            g_printerr("Could not create copy of incoming caps\n");
            return -1;
        }

        /* change format to S32LE to force dolby_audio_convert */
        GValue format = G_VALUE_INIT;
        g_value_init(&format, G_TYPE_STRING);
        g_value_set_string(&format, "S32LE");
        gst_caps_set_value(new_caps, "format", &format);
        g_value_unset (&format);

        // Limit the below channel re-mapping only to the AAC codec type
        if ((cur_stream_type_ == GST_STREAM_TYPE_ENCODED) && (cur_codec_type_ == GST_CODEC_TYPE_AAC)) {
            if (channel_count_ == 6) {
                guint64 channel_mask = 0xc0f;
                gst_caps_set_simple(new_caps, "channel-mask", GST_TYPE_BITMASK, channel_mask, NULL);
            } else if (channel_count_ == 2) {
                /* for 2ch AAC stream, audioconvert + capsfilter is not needed because the
                 * decoder outout will be in F32LE format which is supported by DAP */
                gst_caps_unref(new_caps);
                return 0;
            }
        }
        gchar *new_caps_str = gst_caps_to_string(new_caps);
        GST_DEBUG_OBJECT(pipeline_, "updated caps: %s", new_caps_str);
        ADK_LOG_DEBUG(LOGTAG "Updated compatible caps:%s", new_caps_str);
        g_free(new_caps_str);
        g_object_set(G_OBJECT(dolby_caps_filter_), "caps", new_caps, NULL);
        gst_caps_unref(new_caps);

        if (!gst_bin_add(GST_BIN(pipeline_), dolby_caps_filter_)) {
            ADK_LOG_ERROR(LOGTAG " dolby_caps_filter is not added to pipeline\n");
            return -1;
        } else {
            auto it = plugin_vector_.begin();
            plugin_vector_.insert(it, dolby_caps_filter_);
            bin_ele_stacks_.pipeline_stack.push(dolby_caps_filter_);
            ADK_LOG_DEBUG(LOGTAG " dolby_caps_filter is added to pipeline\n");
        }
        if (!gst_bin_add(GST_BIN(pipeline_), dolby_audio_convert_)) {
            ADK_LOG_ERROR(LOGTAG " dolby_audio_convert is not added to pipeline\n");
            return -1;
        } else {
            auto it = plugin_vector_.begin();
            plugin_vector_.insert(it, dolby_audio_convert_);
            bin_ele_stacks_.pipeline_stack.push(dolby_audio_convert_);
            ADK_LOG_DEBUG(LOGTAG " dolby_audio_convert is added to pipeline\n");
        }
        ADK_LOG_INFO(LOGTAG " size of PP plugin elements vector now is %d", plugin_vector_.size());
    } else {
        GST_DEBUG_OBJECT(pipeline_, "audioconvert and capsfilter are not available");
        ADK_LOG_ERROR(LOGTAG "audioconvert and capsfilter are not available");
        return -1;
    }
    return 0;
}

int MediaPlayerPrivate::LinkMelodBin(GstElement *element) {
    ADK_LOG_INFO(LOGTAG " :%s\n", __func__);

    if (!AddMelodBinToPipeline()) {
        return -1;
    }

    GstElement *sink = NULL;
    gchar *name;

    g_object_get(G_OBJECT(element), "name", &name, NULL);

    ADK_LOG_INFO(LOGTAG "TTP enbled:%d", is_ttp_enabled_);
    if (is_ttp_enabled_) {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsedirectsink");
        sink = pulsedirectsink_;
    } else {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsesink");
        sink = pulsesink_;
    }

    ADK_LOG_INFO(LOGTAG " linking..%s->melod\n", name);
    GST_DEBUG_OBJECT(pipeline_, "linking..%s->melod", name);
    if (!gst_element_link(element, melod_postproc_bin_)) {
        GST_CAT_ERROR(GST_CAT_DEFAULT, "Could not link %s to melod\n", name);
        ADK_LOG_ERROR(LOGTAG " Could not link %s to melod\n", name);
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG "linked %s to melod\n", name);
    }

    GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT,
        sink);
    ADK_LOG_INFO(LOGTAG "adding sink to pipeline");
    if (!gst_bin_add(GST_BIN(pipeline_), sink)) {
        ADK_LOG_ERROR(LOGTAG "Sink is not added pipeline\n");
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG "Sink is added pipeline\n");
        bin_ele_stacks_.pipeline_stack.push(sink);
    }

    ADK_LOG_INFO(LOGTAG " linking..melod->sink\n");
    GST_DEBUG_OBJECT(pipeline_, "linking..melod->sink");
    if (!gst_element_link_many(melod_postproc_bin_, sink, NULL)) {
        g_printerr("Could not link melod to sink\n");
        ADK_LOG_ERROR(LOGTAG " Could not link melod to sink\n");
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG "linked melod to sink\n");
    }
    return 0;
}

int MediaPlayerPrivate::LinkDap(GstElement *element){
    ADK_LOG_DEBUG(LOGTAG "In function %s\n", __func__);
    GstCaps *i_caps_bm;
    GstElement *sink;
    GstElement *temp;
    const gchar *name;
    const gchar *name2;
    std::unique_ptr<const gchar, gcharFree> name2_ptr;
    GstPad *pad;

    g_object_get(G_OBJECT(element), "name", &name, NULL);
    std::unique_ptr<const gchar, gcharFree> name_ptr {name};

    if (is_ttp_enabled_) {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsedirectsink");
        sink = pulsedirectsink_;
    } else {
        ADK_LOG_INFO(LOGTAG "Sink used is pulsesink");
        sink = pulsesink_;
    }
    GST_DEBUG_OBJECT(pipeline_, "adding %" GST_PTR_FORMAT,
        sink);
    ADK_LOG_INFO(LOGTAG "adding sink to pipeline");
    if (!gst_bin_add(GST_BIN(pipeline_), sink)) {
        ADK_LOG_ERROR(LOGTAG "Sink is not added pipeline\n");
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG "Sink is added pipeline\n");
        bin_ele_stacks_.pipeline_stack.push(sink);
    }

    if(is_melod_bm_present_){
        ADK_LOG_DEBUG(LOGTAG "Melod BM is present in topology for PCM\n");

         g_print(" Channal vector from db is:\n");
        for (auto i = channel_string_.begin(); i != channel_string_.end(); ++i)
            std::cout << *i << "\t";
        g_print("\n");

        guint64 channel_mask = GetChannelMaskFromChannelMap(hw_channel_count_, channel_string_);
        ADK_LOG_DEBUG(" The hw channel count at end is %d\n", hw_channel_count_);
        ADK_LOG_DEBUG(" The channel mask from calculation is %0x\n", channel_mask);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "channel mask from calculation is = %0x", channel_mask);


        if (melod_bassmanagement_ && melod_audioconvert_bm_) {
            g_print("Melod BassManagement will be added\n");
            i_caps_bm = gst_caps_new_simple("audio/x-raw",
                "channels", G_TYPE_INT, hw_channel_count_,
                "channel-mask", GST_TYPE_BITMASK, channel_mask,
                "format", G_TYPE_STRING, "S32LE",
                "layout", G_TYPE_STRING, "interleaved",
                NULL);
            /* Set caps */
            g_object_set(G_OBJECT(melod_capsfilter_bm_), "caps", i_caps_bm, NULL);
            gst_caps_unref(i_caps_bm);
            GValue v = G_VALUE_INIT;
            g_value_init(&v, GST_TYPE_ARRAY);  // empty matrix gives (truncated) identity matrix for "mix-matrix"
            g_object_set_property(G_OBJECT(melod_audioconvert_bm_), "mix-matrix", &v);
            g_value_unset(&v);

            EmptyMelodBin();
            if(!gst_bin_add(GST_BIN(pipeline_), melod_audioconvert_bm_)){
                ADK_LOG_ERROR(LOGTAG "melod_audioconvert_bm is not added pipeline\n");
                return -1;
            } else {
                ADK_LOG_INFO(LOGTAG "melod_audioconvert_bm is added pipeline\n");
                bin_ele_stacks_.pipeline_stack.push(melod_audioconvert_bm_);
            }

            if(!gst_bin_add(GST_BIN(pipeline_), melod_capsfilter_bm_)){
                ADK_LOG_ERROR(LOGTAG "bm_capsfilter is not added pipeline\n");
                return -1;
            } else {
                ADK_LOG_INFO(LOGTAG "bm_capsfilter is added pipeline\n");
                bin_ele_stacks_.pipeline_stack.push(melod_capsfilter_bm_);
            }

            if(!gst_bin_add(GST_BIN(pipeline_), melod_bassmanagement_)){
                ADK_LOG_ERROR(LOGTAG "melod_bassmanagement is not added pipeline\n");
                return -1;
            } else {
                ADK_LOG_INFO(LOGTAG "melod_bassmanagement is added pipeline\n");
                bin_ele_stacks_.pipeline_stack.push(melod_bassmanagement_);
            }
            ADK_LOG_DEBUG(LOGTAG " Linking %s to audioconvert\n", name);
            if(gst_element_link(element, melod_audioconvert_bm_)){
                ADK_LOG_DEBUG(LOGTAG " Linked %s to audioconvert\n", name);
            } else {
                ADK_LOG_DEBUG(LOGTAG "Couldn't link %s to audioconvert\n", name);
                return -1;
            }
            ADK_LOG_DEBUG(LOGTAG " Linking audioconvert to capsfilter\n");
            if (!gst_element_link_pads(melod_audioconvert_bm_, "src", melod_capsfilter_bm_, "sink")) {
                ADK_LOG_ERROR(LOGTAG "Couldn't link audioconvert and bm_capsfilter\n");
                return -1;
            } else {
                ADK_LOG_DEBUG(LOGTAG "linked audioconvert and capsfilter\n");
            }
            ADK_LOG_DEBUG(LOGTAG " Linking capsfilter to melod bassmanagement\n");
            if (!gst_element_link_pads(melod_capsfilter_bm_, "src", melod_bassmanagement_, "sink")) {
                ADK_LOG_ERROR(LOGTAG "Couldn't link bm_scapsfilter to melod bassmanagement\n");
                return -1;
            } else {
                ADK_LOG_DEBUG(LOGTAG "linked bm_capsfilter to melod bassmanagement\n");
            }
            temp = melod_bassmanagement_;

            //Add Melod BM sink pad probe.
            pad = gst_element_get_static_pad(melod_bassmanagement_, "sink");
            melod_bm_sink_pad_probe_id = gst_pad_add_probe(pad,
                (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
                MelodBMSinkPadProbeCallback, this, NULL);
            gst_object_unref(pad);

            if(melod_bm_sink_pad_probe_id) {
                ADK_LOG_INFO(LOGTAG "%s: Melod BM sink pad probe added successfully", __func__);
            } else {
                ADK_LOG_INFO(LOGTAG "%s: Melod BM sink pad probe failed to add", __func__);
            }
            MelodBMInit();
        }
    } else {
        ADK_LOG_DEBUG(LOGTAG "Melod BM is not present in topology for PCM\n");
        temp = element;
    }
    g_object_get(G_OBJECT(temp), "name", &name2, NULL);
    name2_ptr.reset(name2);
    ADK_LOG_INFO(LOGTAG " linking..%s->sink\n", name2);
    GST_DEBUG_OBJECT(pipeline_, "linking..%s->sink", name2);

    if (!gst_element_link(temp, sink)) {
        ADK_LOG_ERROR(LOGTAG " Could not link %s to sink\n", name2);
        return -1;
    } else {
        ADK_LOG_INFO(LOGTAG "linked %s to sink\n", name2);
    }
    return 0;
}

/* to update the sample rate modified by the upstream elements in the pipeline
 * and use the same to initialize melod bassmanagement plugin
 */
GstPadProbeReturn MediaPlayerPrivate::MelodBMSinkPadProbeCallback(
    GstPad *pad, GstPadProbeInfo *info, gpointer user_data){
    ADK_LOG_DEBUG(LOGTAG " IN Func %s\n", __func__);
    auto priv = static_cast<MediaPlayerPrivate *>(user_data);

    GstEvent *event = NULL;
    const GstStructure *event_structure = NULL;
    GstStructure *s = NULL;
    GstCaps *caps = NULL;
    GstEventType event_type;
    const GValue *val = NULL;
    guint64 mask;

    event = gst_pad_probe_info_get_event(info);
    event_type = event->type;

    if(event)
        event_structure = gst_event_get_structure(event);

    /* to re-initialize properties as the flush event received in plugin
     * will reinitialize the melod module sending stream discontinuity event
     * to the application which will reset the properties to default values
     */
    if (gst_structure_has_name(event_structure, "discontinuity")) {
        ADK_LOG_INFO(LOGTAG "Pass stream discontinuity to pulsedirectsink "
            "from Melodbmprobe");
        GST_DEBUG_OBJECT (priv->pipeline_, "Pass stream discontinuity to "
            "pulsedirectsink from Melodbmprobe");
        priv->MelodBMInit();
        return GST_PAD_PROBE_PASS;
    }
    switch (event_type) {
        case GST_EVENT_CAPS:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "melod bassmanagement sink pad is blocked now");
            ADK_LOG_INFO(LOGTAG "melod_bassmanagement sink pad is blocked now");
            ADK_LOG_DEBUG(LOGTAG "%s: The channel count before updation is %d\n",
                __func__, priv->channel_count_);
            ADK_LOG_DEBUG(LOGTAG "%s: The channel mask before updation is %0x\n",
                __func__, priv->channel_mask_);
            ADK_LOG_DEBUG(LOGTAG "%s: The sample rate before updation is %d\n",
                __func__, priv->sample_rate_);
            /* Parsing the caps */
            gst_event_parse_caps(event, &caps);
            priv->caps_ = caps;
            s = gst_caps_get_structure(caps, 0);
            val = gst_structure_get_value(s, "rate");
            if (val)
                priv->sample_rate_ = g_value_get_int(val);
            val = gst_structure_get_value(s, "channels");
            if (val)
                priv->channel_count_ = g_value_get_int(val);
             val = gst_structure_get_value(s, "format");
            if (val){
                g_print("The format now is %s\n", priv->format_);
                priv->format_ = g_value_get_string(val);
            }
            gst_structure_get (s, "channel-mask", GST_TYPE_BITMASK, &mask, NULL);
            ADK_LOG_INFO(LOGTAG " channel mask from caps is  %0x\n", mask);
            priv->channel_mask_ = mask;
            ADK_LOG_DEBUG(LOGTAG "%s: The channel mask  after updation is %0x\n",
            __func__, priv->channel_mask_);
            ADK_LOG_DEBUG(LOGTAG "%s: The sample rate after updation is %d\n",
            __func__, priv->sample_rate_);
            ADK_LOG_DEBUG(LOGTAG "%s: The channel count after updation is %d\n",
            __func__, priv->channel_count_);
            priv->MelodBMInit();
            ADK_LOG_DEBUG(LOGTAG " Unblocking melodbm pad probe\n");
            return GST_PAD_PROBE_PASS;
        default:
            return GST_PAD_PROBE_PASS;
    }
}
#endif
int MediaPlayerPrivate::LinkSink(GstElement *element) {
    GstElement *sink;
    GstElement *temp;
    const gchar *name = NULL;
    const gchar *pp_name = NULL;
    std::unique_ptr<const gchar, gcharFree> name_ptr;
    std::unique_ptr<const gchar, gcharFree> pp_name_ptr;
    GstStateChangeReturn state;
    GstElement *pp_element = NULL;

    g_object_get(G_OBJECT(element), "name", &name, NULL);
    name_ptr.reset(name);
#ifdef MELOD_DOLBY_PP_PLUGINS
    ADK_LOG_INFO(LOGTAG " %s:%d DRC disabled:%d\n", __func__,  __LINE__, disable_drc_);
    if (!SetDefaultPPElements()) {
        ADK_LOG_ERROR(LOGTAG " %s: SetDefaultPPElements failed", __func__);
        ADK_LOG_INFO(LOGTAG " %s will be linked to sink\n", name);
        temp = element;
        goto exit;
    } else {
        ADK_LOG_INFO(LOGTAG " %s: SetDefaultPPElements successfull\n", __func__);
    }

    pp_element = gst_bin_get_by_name(GST_BIN(pipeline_), "dap");
    if(pp_element){
        is_dap_enabled_ = true;
        disable_drc_ = true;
        ADK_LOG_INFO(LOGTAG " %s:%d DRC disabled:%d\n", __func__,  __LINE__, disable_drc_);
        dap_props.static_params.speakers = spkr_mask_;
        dap_props.static_params.is_speakers_updated = false;
        dlb_dap_update_static (&dap_props, dap_, dolby_graph_);
        if(EnableAudioconvertForDapPostprocessing(element) < 0){
            ADK_LOG_ERROR(LOGTAG "Could not enable audioconvert before DAP post processing in the pipeline\n");
            return -1;
        }
    }
#endif
    pp_element = gst_bin_get_by_name(GST_BIN(pipeline_), "audioresampler");
    if (pp_element) {
        g_object_set(G_OBJECT(pp_element), "mode", 1, NULL);
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    g_object_get(G_OBJECT(element), "name", &name, NULL);
    name_ptr.reset(name);
    if(plugin_vector_.size() > 0){
        g_object_get(G_OBJECT(plugin_vector_[0]), "name", &pp_name, NULL);
        pp_name_ptr.reset(pp_name);
        GST_DEBUG_OBJECT(pipeline_, "linking..%s -> %s", name, pp_name);
        ADK_LOG_INFO(LOGTAG " linking..%s-> %s", name, pp_name);
        if (!gst_element_link(element, plugin_vector_[0])) {
            ADK_LOG_ERROR(LOGTAG " Could not link %s to %s", name, pp_name);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG " Linked %s to %s\n", name, pp_name);
        }
        if (link_topology_plugins() < 0) {
            ADK_LOG_ERROR(LOGTAG "PP plugins were not linked properly\n");
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG "PP plugins linked properly\n");
        }
        temp = plugin_vector_.back();
    }
    if(is_dap_enabled_){
        ADK_LOG_DEBUG(LOGTAG " DAP post processing is enabled for PCM stream\n");
        if(LinkDap(plugin_vector_.back()) < 0){
            ADK_LOG_ERROR(LOGTAG "Couldn't  add and link DAP\n");
            return -1;
        } else {
            ADK_LOG_DEBUG(LOGTAG "Added and linked DAP\n");
            return 0;
        }
    }
#endif
exit:
#ifdef MELOD_DOLBY_PP_PLUGINS
    if (LinkMelodBin(temp) < 0) {
        ADK_LOG_ERROR(LOGTAG "Couldn't  add and link melodBin\n");
        return -1;
    }
    ADK_LOG_INFO(LOGTAG "Added and Linked melodBin to pipeline\n");
#endif
    ADK_LOG_INFO(LOGTAG
        "The number of elements in pipeline are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(pipeline_)));
    return 0;
}

void MediaPlayerPrivate::setSnakeTopoProps(GstElement *element, uint32_t topo_id) {
    gboolean topo_supported = FALSE;
    for (auto it = dsp_topos_.begin(); it != dsp_topos_.end(); it++) {
        if(topo_id == it->topoid) {
            topo_supported = TRUE;
            g_object_set(G_OBJECT(element), "TopologyId", it->topoid, NULL);
            g_object_set(G_OBJECT(element), "AppType", it->app_type, NULL);
            ADK_LOG_INFO(LOGTAG " adsppostproc: Setting TopologyId to 0x%08x"
                " and AppType to 0x%08x", it->topoid, it->app_type);
        }
    }
    if (topo_supported == FALSE) {
        ADK_LOG_WARNING(LOGTAG " TopologyId:0x%x not supported", topo_id);
    }
}

bool MediaPlayerPrivate::MakePPPlugins() {
    ADK_LOG_INFO(LOGTAG "MakePPPlugins: Read the PP topology\n");
#ifdef MELOD_DOLBY_PP_PLUGINS
    ADK_LOG_INFO(LOGTAG "player flags are %d\n", player_flags_);
    if ((player_flags_ & MediaPlayer::Flags::EnableLiveSource) &&
        !(player_flags_ & MediaPlayer::Flags::DisableDecoder)) {
        ADK_LOG_INFO("OAR will be created only for LiveSource kind of players\n");
        oar_ = gst_element_factory_make("oar", "oar");
        if (!oar_) {
            GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby OAR not found! Atmos processing is disabled");
            ADK_LOG_WARNING(LOGTAG "Dolby OAR not found! Atmos processing is disabled");
            oar_ = gst_element_factory_make("identity", "oar_passthrough");
            g_object_set(G_OBJECT(oar_), "signal-handoffs", FALSE, NULL);
        } else {
            g_object_set(G_OBJECT(oar_), "speaker-bitfield", 1039, NULL);
            PluginNameToElement.insert({adk::mediaplayerlib::kOar, oar_});
        }
    } else {
        ADK_LOG_INFO("OAR will be not created for Non-LiveSource kind of players\n");
    }
#endif
    for (auto j = codec_topology_.CodecPluginVector.begin();
         j != codec_topology_.CodecPluginVector.end(); j++) {
        ADK_LOG_INFO(LOGTAG "The codec name is %s\n", j->codec_name.c_str());
        for (auto k = j->PPPluginVector.begin(); k != j->PPPluginVector.end(); k++) {
            GstElement *temp;
            if ((k->plugin_name.compare(adk::mediaplayerlib::kMelodBassManagement)) == 0) {
                g_print(" bass-management is present in topology for %s\n", j->codec_name.c_str());
                is_bm_enable[j->codec_name] = true;
            }
            for (auto itr = PluginNameToElement.begin(); itr != PluginNameToElement.end(); ++itr) {
                if (itr->first.compare(k->plugin_name) == 0) {
                    g_print("%s: Plugin name matched with %s\n", k->plugin_name.c_str(), itr->first.c_str());
                    if (!itr->second) {
                        if((k->plugin_name.compare("neuralx")) == 0){
                            temp = gst_element_factory_make("dtsxdec", k->plugin_name.c_str());
                            if(!temp){
                                k->plugin_name += "_passthrough";
                                g_print("neuralx failed, identity will be created\n");
                                temp = gst_element_factory_make("identity", k->plugin_name.c_str());
                                g_object_set(G_OBJECT(temp), "signal-handoffs", FALSE, NULL);
                            } else {
                                g_print("neuralx created, set pcm property\n");
                                g_object_set(G_OBJECT(temp), "postprocesspcm", 1, NULL);
                            }
                        } else {
                            temp = gst_element_factory_make(k->factoryname.c_str(), k->plugin_name.c_str());
                            if (!temp) {
                                k->plugin_name += "_passthrough";
                                ADK_LOG_WARNING(LOGTAG " Couldn't create %s\n, creating %s pass through\n", k->plugin_name.c_str(), k->plugin_name.c_str());
                                temp = gst_element_factory_make("identity", k->plugin_name.c_str());
                                g_object_set(G_OBJECT(temp), "signal-handoffs", FALSE, NULL);
                            }
#ifdef MELOD_DOLBY_PP_PLUGINS
                            if ((k->plugin_name.compare("dap")) == 0) {
                                g_print("Plugin is DAP\n");
                                dap_ = temp;
                                InitDolbyRelated();
                                dlb_dap_update_dynamic (&dap_props, dap_);
                            }
                            if ((k->factoryname.compare("adsppostproc")) == 0) {
                                ADK_LOG_INFO(LOGTAG "setting properties for snake topology");
                                setSnakeTopoProps(temp, k->topologyId);
                            }
                            if (k->plugin_name.rfind("capsfilter_adsppostproc", 0) == 0) {
                                ADK_LOG_INFO(LOGTAG "setting capsfilter properties for snake topology");
                                GST_CAT_DEBUG(GST_CAT_DEFAULT, "setting capsfilter properties for snake topology");
                                GstCaps *temp_caps = gst_caps_new_simple("audio/x-raw",
                                    "format", G_TYPE_STRING, "S16LE", NULL);
                                g_object_set(G_OBJECT(temp), "caps", temp_caps, NULL);
                                gst_caps_unref(temp_caps);
                            }
#endif
                        }
#ifdef MELOD_DOLBY_PP_PLUGINS
                        if ((k->plugin_name.compare("soundx")) == 0) {
                            ADK_LOG_INFO(LOGTAG "setting soundx-out-mode to 4");
                            g_object_set(G_OBJECT(temp), "soundx-out-mode", 4, NULL);
                        }
#endif
                        g_print("created %s\n", k->plugin_name.c_str());
                        itr->second = temp;
                        k->element = temp;
                    } else {
                        g_print("%s : %s plugin is already created\n", k->plugin_name.c_str(), itr->first.c_str());
                        k->element = itr->second;
                    }
                }
            }
        }
    }
    return true;
}

bool MediaPlayerPrivate::CreatePPTopologyElements(){
    if (PABusInit() < 0) {
        ADK_LOG_ERROR("%s, " LOGTAG "Pulse Audio DBus init failed", app_name_.c_str());
    } else {
        ADK_LOG_INFO("%s, " LOGTAG "Pulse Audio DBus init success", app_name_.c_str());
#ifdef MELOD_DOLBY_PP_PLUGINS
        ReadDSPTopologies();
#endif // MELOD_DOLBY_PP_PLUGINS
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    if (!MakePPPlugins()) {
        ADK_LOG_ERROR(LOGTAG "Couldn't create all PP plugins from topology\n");
        return false;
    } else {
        ADK_LOG_INFO(LOGTAG "Created required PP plugins from topology\n");
    }
    if ( !is_live_src_ ) {
        // Add PP elements to the pipeline
        if (!SetDefaultPPElements()) {
            ADK_LOG_ERROR(LOGTAG " %s: SetDefaultPPElements failed", __func__);
        } else {
            ADK_LOG_INFO(LOGTAG " %s: SetDefaultPPElements successfull\n", __func__);
        }
        // Link the PP elements
        if (plugin_vector_.size() > 0) {
            if (link_topology_plugins() < 0) {
                ADK_LOG_ERROR(LOGTAG "PP plugins were not linked properly\n");
                return false;
            } else {
                ADK_LOG_INFO(LOGTAG "PP plugins linked properly\n");
            }
            // Link the last element to meloD bin if meloD bin is present
            if (melod_postproc_bin_) {
                GstPad *srcpad = gst_element_get_static_pad(plugin_vector_.back(), "src");
                GstPad *melodbin_sinkpad = gst_element_get_static_pad(melod_postproc_bin_, "sink");
                GstPadLinkReturn link_ret = gst_pad_link(srcpad, melodbin_sinkpad);
                if (link_ret != GST_PAD_LINK_OK) {
                    ADK_LOG_ERROR(LOGTAG "%s :: Line %d, gst_pad_link failed", __func__, __LINE__);
                    ADK_LOG_ERROR(LOGTAG " %s: %s pad of %s --> %s pad of %s  failed...",
                        __func__,
                        GST_PAD_NAME(srcpad), GST_ELEMENT_NAME(GST_PAD_PARENT(srcpad)),
                        GST_PAD_NAME(melodbin_sinkpad), GST_ELEMENT_NAME(GST_PAD_PARENT(melodbin_sinkpad)));
                    ADK_LOG_ERROR(LOGTAG " %s: Failed -- %d:%s", __func__,
                        link_ret, gst_pad_link_get_name (link_ret));
                } else {
                   ADK_LOG_INFO(LOGTAG " %s: %s pad of %s --> %s pad of %s  success...",
                        __func__,
                        GST_PAD_NAME(srcpad), GST_ELEMENT_NAME(GST_PAD_PARENT(srcpad)),
                        GST_PAD_NAME(melodbin_sinkpad), GST_ELEMENT_NAME(GST_PAD_PARENT(melodbin_sinkpad)));
                }
                gst_object_unref(srcpad);
                gst_object_unref(melodbin_sinkpad);
            } else {
                // If meloD not present, link last element to pulsedirectsink
                if (!gst_element_link(plugin_vector_.back(), pulsesink_)) {
                    ADK_LOG_ERROR(LOGTAG " %s: Could not link %s -> %s", __func__,
                        GST_ELEMENT_NAME(plugin_vector_.back()),
                        GST_ELEMENT_NAME(pulsesink_));
                } else {
                    ADK_LOG_INFO(LOGTAG " %s: Linked success %s -> %s", __func__,
                        GST_ELEMENT_NAME(plugin_vector_.back()),
                        GST_ELEMENT_NAME(pulsesink_));
                }
            }
        }
    }
#endif
    return true;
}

bool MediaPlayerPrivate::CheckCodec(){
    ADK_LOG_DEBUG(LOGTAG " Current codec is %s\n", current_codec_.c_str());
    for (auto it = codec_topology_.CodecPluginVector.begin();  it != codec_topology_.CodecPluginVector.end(); it++){
        if((it->codec_name.compare(current_codec_.c_str())) == 0){
            ADK_LOG_DEBUG(LOGTAG " Codec %s is found in topology\n", current_codec_.c_str());
            return true;
        }
    }
    return false;
}

bool MediaPlayerPrivate::SetDefaultPPElements() {
    ADK_LOG_INFO(LOGTAG "MediaPlayerPrivate::SetDefaultPPElements\n");

    if(!CheckCodec()){
        ADK_LOG_DEBUG(LOGTAG " Current codec is not found in topology, so current codec is changed to Others\n");
        current_codec_ = "Others";
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    if(is_bm_enable[current_codec_]){
        ADK_LOG_DEBUG(LOGTAG " For %s codec bm is enabled\n", current_codec_.c_str());
        is_melod_bm_present_ =  true;
    } else {
        ADK_LOG_DEBUG(LOGTAG " For %s codec bm is disabled\n", current_codec_.c_str());
        is_melod_bm_present_ =  false;
    }
#endif
    for (auto j = codec_topology_.CodecPluginVector.begin();
         j != codec_topology_.CodecPluginVector.end(); j++) {
        if ((current_codec_.compare(j->codec_name)) == 0) {
            ADK_LOG_INFO(LOGTAG " The codec from topology is %s\n", j->codec_name.c_str());
            ADK_LOG_INFO(LOGTAG " The current codec is %s\n", current_codec_.c_str());
            if (j->PPPluginVector.size() == 0) {
                ADK_LOG_ERROR(LOGTAG "PP plugins are not created... No plugins are available for %s\n",
                    current_codec_.c_str());
                return false;
            }
            for (auto k = j->PPPluginVector.begin(); k != j->PPPluginVector.end(); k++) {
                if ((k->plugin_name.compare(adk::mediaplayerlib::kMelodBassManagement)) == 0) {
                    g_print(" Melod Bass-Management is present in topology \n");
                    continue;
                }
                if (!gst_bin_add(GST_BIN(pipeline_), k->element)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT,
                        "%s was not added to pipeline\n", k->plugin_name.c_str());
                    ADK_LOG_INFO(LOGTAG "%s was not added to pipeline\n",
                        k->plugin_name.c_str());
                    return false;
                } else {
                    ADK_LOG_INFO(LOGTAG " %s was added to pipeline\n",
                        k->plugin_name.c_str());
                    bin_ele_stacks_.pipeline_stack.push(k->element);
                    plugin_vector_.push_back(k->element);
                }
            }
            ADK_LOG_INFO(LOGTAG
                "The number of elements in pipeline after adding PP plugins are %d\n",
                GST_BIN_NUMCHILDREN(GST_BIN(pipeline_)));
            ADK_LOG_INFO(LOGTAG " size of PP plugin elements vector %d", plugin_vector_.size());
            return true;
        }
    }
    ADK_LOG_WARNING(LOGTAG "No PP plugins are available for %s codec", current_codec_.c_str());
    return false;
}

gboolean MediaPlayerPrivate::IsNonDolbyCodec(gst_codec_type_t codec_type) {
    gboolean ret = FALSE;

    if ((codec_type == GST_CODEC_TYPE_DTSX)
        || (codec_type == GST_CODEC_TYPE_MP3)
        || (codec_type == GST_CODEC_TYPE_AAC)
        || (codec_type == GST_CODEC_TYPE_WMA)
        || (codec_type == GST_CODEC_TYPE_ALS))
        ret = TRUE;
    return ret;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::SetDolbyGraph(std::string graph) {
    //TBD setting dolby graph based on codec
}
void MediaPlayerPrivate::SetVirtualXGraph(std::string graph) {
    //TBD setting virtualx graph based on codec
}
#endif

int MediaPlayerPrivate::RemoveElementsFromBin(GstElement *element,
    std::stack<GstElement *> bin_stack) {
    const gchar *name;
    const gchar *bin_name;

    if (bin_stack.empty()) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "pipeline is empty\n");
        ADK_LOG_ERROR(LOGTAG "pipeline is empty\n");
    }

    /* Remove dual mono bin, if it's in pipeline */
    auto dual_mono_bin = gst_bin_get_by_name(GST_BIN(pipeline_), "Dual-Mono-Bin");
    if (NULL != dual_mono_bin) {
        if(is_dap_enabled_){
            if((NULL != gst_bin_get_by_name(GST_BIN(pipeline_),
                adk::mediaplayerlib::kDualmonoDapAudioconvert)) &&
                (NULL != gst_bin_get_by_name(GST_BIN(pipeline_),
                adk::mediaplayerlib::kDualmonoDapFilter))) {
                if (!gst_bin_remove(GST_BIN(pipeline_), dualmono_dap_audioconvert_)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT,
                        "%s: couldn't remove dualmono_dap_audioconvert", __func__);
                    ADK_LOG_ERROR(LOGTAG
                        "%s couldn't remove dualmono_dap_audioconvert", __func__);
                } else {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT,
                        "%s: removed dualmono_dap_audioconvert", __func__);
                    ADK_LOG_INFO(LOGTAG
                        "%s removed dualmono_dap_audioconvert", __func__);
                }
                if (!gst_bin_remove(GST_BIN(pipeline_), dualmono_dap_filter_)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT,
                        "%s: couldn't remove dualmono_dap_filter", __func__);
                    ADK_LOG_ERROR(LOGTAG "%s couldn't remove dualmono_dap_filter", __func__);
                } else {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "removed dualmono_dap_filter");
                    ADK_LOG_INFO(LOGTAG "%s removed dualmono_dap_filter", __func__);
                }
            }
        }
        if (!gst_bin_remove(GST_BIN(pipeline_), dual_mono_bin)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't remove Dual-Mono-Bin");
            ADK_LOG_ERROR(LOGTAG "%s couldn't remove Dual-Mono-Bin", __func__);
        } else {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "removed Dual-Mono-Bin");
            ADK_LOG_INFO(LOGTAG "%s removed Dual-Mono-Bin", __func__);
        }
    }

    while (GST_BIN_NUMCHILDREN(GST_BIN(element)) > 0) {
        auto ele = bin_stack.top();
        g_object_get(G_OBJECT(ele), "name", &name, NULL);
        g_object_get(G_OBJECT(element), "name", &bin_name, NULL);
        std::unique_ptr<const gchar, gcharFree> name_ptr {name};
        std::unique_ptr<const gchar, gcharFree> bin_name_ptr {bin_name};
        ADK_LOG_INFO(LOGTAG " Ref count of %s before removal is %d", name,
            GST_OBJECT_REFCOUNT_VALUE(G_OBJECT(ele)));
        bin_stack.pop();
        gst_object_ref(G_OBJECT(ele));
        if (!gst_bin_remove(GST_BIN(pipeline_), ele)) {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "couldn't remove %s from %s",
                name, bin_name);
            ADK_LOG_ERROR(LOGTAG "couldn't remove %s from %s",
                name, bin_name);
            return -1;
        } else {
            ADK_LOG_INFO(LOGTAG " Ref count of %s after removal is %d", name,
                GST_OBJECT_REFCOUNT_VALUE(G_OBJECT(ele)));
            GST_CAT_DEBUG(GST_CAT_DEFAULT, " removed %s from %s", name, bin_name);
            ADK_LOG_INFO(LOGTAG " removed %s from %s\n", name, bin_name);
        }
    }
    return 0;
}

void MediaPlayerPrivate::DeviceRemoved() {
    ADK_LOG_INFO(LOGTAG " Device got Removed");
    GstState curState;
    GstState pending;
    if (device_status_ == GST_DEVICE_INACTIVE) {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "device is already inactive");
        ADK_LOG_WARNING(LOGTAG "device is already inactive\n");
        return;
    }
    ADK_LOG_INFO(LOGTAG "%s: acquiring guarded lock of pipeline mutex", __func__);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: acquiring guarded lock of pipeline mutex", __func__);
    std::lock_guard<std::mutex> lock(pipeline_mutex_);
    ADK_LOG_INFO(LOGTAG "%s: acquired guarded lock of pipeline mutex", __func__);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: acquired guarded lock of pipeline mutex", __func__);

    GST_CAT_DEBUG(GST_CAT_DEFAULT,
        "The number of elements in pipeline before removal are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(pipeline_)));
    ADK_LOG_INFO(LOGTAG "The number of elements in pipeline before removal are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(pipeline_)));

    ADK_LOG_INFO(LOGTAG " %s - setting pipeline state to NULL", __func__);
    auto stateChangeRet = gst_element_set_state(GST_ELEMENT(pipeline_), GST_STATE_NULL);
    ADK_LOG_INFO(LOGTAG " %s - pipeline state set to NULL ret(%d)", __func__, stateChangeRet);
    device_status_ = GST_DEVICE_INACTIVE;
    current_stream_format_ = STREAM_FORMAT_UNKNOWN;
#ifdef DUALMONO_ENABLED
    /* Reset the is_current_stream_dual_mono variable*/
    dual_mono_info_.is_current_stream_dual_mono = FALSE;
#endif /* DUALMONO_ENABLED */
    StateChanged(MediaPlayer::State::Stopped);
    ADK_LOG_INFO(LOGTAG
        "Pipeline is set to NULL state...removing elements from pipeline\n");
    GST_CAT_DEBUG(GST_CAT_DEFAULT,
        "Pipeline is set to NULL state...removing elements from pipeline\n");
cleanup:
    ADK_LOG_INFO(LOGTAG " size of PP plugin vector before removal is %d\n", plugin_vector_.size());
    auto it = plugin_vector_.begin();
    while (it != plugin_vector_.end()) {
        it = plugin_vector_.erase(it);
    }
    ADK_LOG_INFO(LOGTAG " size of PP plugin vector after removal is %d\n", plugin_vector_.size());

    //Remove Melod BM sink pad probe if added while linking dap and melod.
    if(melod_bm_sink_pad_probe_id) {
        GstPad *pad;
        pad = gst_element_get_static_pad(melod_bassmanagement_, "sink");
        gst_pad_remove_probe(pad, melod_bm_sink_pad_probe_id);
        ADK_LOG_INFO(LOGTAG "%s: removed Melod BM sink pad probe", __func__);
        gst_object_unref(pad);
        //resetting Melod BM sink pad probe id.
        melod_bm_sink_pad_probe_id = 0;
    }

    if (RemoveElementsFromBin(GST_ELEMENT(pipeline_), bin_ele_stacks_.pipeline_stack) < 0) {
        ADK_LOG_ERROR(LOGTAG "All the elements can't be removed from pipeline");
        g_printerr("All the elements can't be removed from pipeline");
        ADK_LOG_ERROR(LOGTAG "All the elements can't be removed from pipeline");
        return;
    }
    ADK_LOG_INFO(LOGTAG "The number of elements in pipeline after removal are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(pipeline_)));
    GST_CAT_DEBUG(GST_CAT_DEFAULT,
        "The number of elements in pipeline after removal are %d\n",
        GST_BIN_NUMCHILDREN(GST_BIN(pipeline_)));
    /*
     * If the active player is myself, then set the active player to empty.
     * The other MPL instances will update the active player status when "Stopped" player state signal received.
     */
    if(active_player_.length() && player_list_[active_player_] == app_name_) {
        active_player_ = "";
    }
}

GstCaps *MediaPlayerPrivate::SetDSDNonNativeCaps(GstCaps *caps) {
    ADK_LOG_INFO(LOGTAG "%s: Setting DSD non-native caps");
    GstStructure *structure = NULL;
    int32_t rate, dsd_type, channels;
    GstCaps *new_caps;

    structure = gst_caps_get_structure(caps, 0);
    gst_structure_get_int(structure, "rate", &rate);
    gst_structure_get_int(structure, "dsd-type", &dsd_type);
    gst_structure_get_int(structure, "channels", &channels);

    new_caps = gst_caps_new_simple("audio/x-dsd", "rate", G_TYPE_INT,
        (rate * dsd_type) / 8, "channels", G_TYPE_INT, channels, "lsbf",
        G_TYPE_BOOLEAN, FALSE, "planar", G_TYPE_BOOLEAN, TRUE, "dsd-type",
        G_TYPE_INT, dsd_type, "non-native", G_TYPE_BOOLEAN, TRUE,
        "capture-frequency", G_TYPE_INT, rate, NULL);

    return new_caps;
}

char *MediaPlayerPrivate::StreamTypeToString(gst_stream_type_t stream_type, gst_codec_type_t codec_type) {
    //TBD Mapping of Streamtype to String
}

MediaPlayerPrivate::PPTable MediaPlayerPrivate::GetPPPropMatchTable(std::string elem_name) {
    /* To handle the multi-instance for Snake topology plugin */
    ADK_LOG_INFO(LOGTAG " %s: input element name %s", __func__, elem_name.c_str());
    if (elem_name.find(adk::mediaplayerlib::kADspPostProc) == 0) {
        elem_name = adk::mediaplayerlib::kADspPostProc;
        ADK_LOG_INFO(LOGTAG " %s: element name changed to %s", __func__, elem_name.c_str());
    }
    if (pp_prop_match.find(elem_name) != pp_prop_match.end()) {
        ADK_LOG_INFO(LOGTAG " PPTable found for %s\n", elem_name.c_str());
        return pp_prop_match[elem_name];
    }
    ADK_LOG_INFO(LOGTAG " PPTable not found for %s\n", elem_name.c_str());
    return {};
}

GstElement *MediaPlayerPrivate::IsPPElementPresent(std::string name) {
    ADK_LOG_INFO("%s, " LOGTAG " %s - %s\n", app_name_.c_str(), __func__, name.c_str());
    GstElement *elem = NULL;
    auto iter = PluginNameToElement.find(name);
    if (iter != PluginNameToElement.end()) {
        elem = iter->second;
        if (!elem) {
            ADK_LOG_INFO("%s, " LOGTAG " %s element is null\n", app_name_.c_str(),
                __func__, name.c_str());
            return elem;
        }
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s - could not find - %s in PluginNameToElement map\n",
            app_name_.c_str(), __func__, name.c_str());
        return elem;
    }

    // commenting below logic as not sure if element name and factory name are same for all cases
    /*gchar *st;
    g_object_get(G_OBJECT(elem), "name", &st, NULL);
    if (std::string(st) != name) {
        elem = NULL;
        ADK_LOG_ERROR("%s, " LOGTAG " %s - %s is not present, \n", app_name_.c_str(),
            __func__, name.c_str());
    }
    g_free(st);*/
#ifdef MELOD_DOLBY_PP_PLUGINS
    if (name == adk::mediaplayerlib::kDap) {
        //elem = dap_;
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kDap)
            elem = NULL;
        g_free(st);
    } else if (name == adk::mediaplayerlib::kMcdyn) {
        //elem = mcdyn_;
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        //if (std::string(st) != adk::mediaplayerlib::kMcdynamics)
        if (std::string(st) != adk::mediaplayerlib::kMcdyn)
            elem = NULL;
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n",
            app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kSoundx) {
        //elem = soundx_;
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kSoundx)
            elem = NULL;
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n",
            app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kNeuralX) {
        //elem = neuralx_;
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kNeuralX)
            elem = NULL;
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n",
            app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kMelodMultibandDrc) {
        //elem = melod_drc_;
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kMelodMultibandDrc)
            elem = NULL;
        else
            g_print(" %s is present in map\n", st);
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n", app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kMelodMatrix) {
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kMelodMatrix)
            elem = NULL;
        else
            g_print(" %s is present in map\n", st);
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n", app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kMelodAround) {
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kMelodAround)
            elem = NULL;
        else
            g_print(" %s is present in map\n", st);
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n", app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kMelodBassManagement) {
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kMelodBassManagement)
            elem = NULL;
        else
            g_print(" %s is present in map\n", st);
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n", app_name_.c_str(), __func__, st);
        g_free(st);
    } else if (name == adk::mediaplayerlib::kMelodBin) {
        gchar *st;
        g_object_get(G_OBJECT(elem), "name", &st, NULL);
        if (std::string(st) != adk::mediaplayerlib::kMelodBin)
            elem = NULL;
        else
            g_print(" %s is present in map\n", st);
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n", app_name_.c_str(), __func__, st);
        g_free(st);
    } /* else if (name == adk::mediaplayerlib::kOar) {
        //elem = oar_;
        gchar *st;
        g_object_get(G_OBJECT(oar_), "name", &st, NULL);
        if (std::string(st) == adk::mediaplayerlib::kOar)
            elem = oar_;
        ADK_LOG_INFO("%s, " LOGTAG " %s , name value is - %s\n", app_name_.c_str(), __func__, st);
        g_free(st);
    }*/
#endif
    return elem;
}

void MediaPlayerPrivate::UpdateGstElemPropertyChar(std::string elem_name, std::string dbus_prop_name, char *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, %s, dbus property name : %s\n", app_name_.c_str(), __func__,
        elem_name.c_str(), dbus_prop_name.c_str());

    GstElement *elem = IsPPElementPresent(elem_name);
    if (!elem) {
        ADK_LOG_INFO("%s, " LOGTAG " %s, element is null, returning\n",
            app_name_.c_str(), __func__);
        return;
    }

    PPTable pp_table = GetPPPropMatchTable(elem_name);
    if (pp_table.empty()) {
        ADK_LOG_INFO("%s, " LOGTAG " %s, PPTable is empty, returning\n",
            app_name_.c_str(), __func__);
        return;
    }

    if (pp_table.find(dbus_prop_name) != pp_table.end()) {
        auto val = pp_table[dbus_prop_name];
        if (std::get<3>(val) == nullptr) {
            std::string prop_name = std::get<1>(val);
            g_object_set(G_OBJECT(elem), prop_name.c_str(), value, NULL);
        } else {
            std::get<3>(val)(value);
        }
        /*switch (std::get<0>(val)) {
            case GstElemPropType::kDirect:
                if (std::get<3>(val) != nullptr) {
                    std::get<3>(val)(&value);
                }
                SetElemPropertyInt(elem, std::get<1>(val), std::get<2>(val), value);
                break;
            case GstElemPropType::kPointer:
                std::get<3>(val)(&value);
                break;
        }*/
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, No entry for - %s in the PPTable of - %s \n",
            app_name_.c_str(), __func__, dbus_prop_name.c_str(), elem_name.c_str());
    }
}

void MediaPlayerPrivate::UpdateGstElemPropertyStr(std::string elem_name, std::string dbus_prop_name, std::string value) {
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::VirtualizerFrontSpeakerAngle(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    virtualizer_t virtualizer = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    virtualizer.virtualizer_front_speaker_angle = static_cast<uint32_t>(val);
    virtualizer.is_valid_virtualizer_front_speaker_angle = 1;
    g_object_set(G_OBJECT(dap_), "virtualizer", &virtualizer, NULL);
}

void MediaPlayerPrivate::VirtualizerSurroundSpeakerAngle(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    virtualizer_t virtualizer = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    virtualizer.virtualizer_surround_speaker_angle = static_cast<uint32_t>(val);
    virtualizer.is_valid_virtualizer_surround_speaker_angle = 1;
    g_object_set(G_OBJECT(dap_), "virtualizer", &virtualizer, NULL);
}

void MediaPlayerPrivate::VirtualizerRearSurroundSpeakerAngle(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    virtualizer_t virtualizer = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    virtualizer.virtualizer_rear_surround_speaker_angle = static_cast<uint32_t>(val);
    virtualizer.is_valid_virtualizer_rear_surround_speaker_angle = 1;
    g_object_set(G_OBJECT(dap_), "virtualizer", &virtualizer, NULL);
}

void MediaPlayerPrivate::VirtualizerHeightSpeakerAngle(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    virtualizer_t virtualizer = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    virtualizer.virtualizer_height_speaker_angle = static_cast<uint32_t>(val);
    virtualizer.is_valid_virtualizer_height_speaker_angle = 1;
    g_object_set(G_OBJECT(dap_), "virtualizer", &virtualizer, NULL);
}

void MediaPlayerPrivate::VirtualizerRearHeightSpeakerAngle(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    virtualizer_t virtualizer = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    virtualizer.virtualizer_rear_height_speaker_angle = static_cast<uint32_t>(val);
    virtualizer.is_valid_virtualizer_rear_height_speaker_angle = 1;
    g_object_set(G_OBJECT(dap_), "virtualizer", &virtualizer, NULL);
}

void MediaPlayerPrivate::IntelligentEqEnable(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    intelligent_equalizer_t ieq = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    ieq.ieq_en = val;
    ieq.is_valid_ieq_en = 1;
    g_object_set(G_OBJECT(dap_), "intelligent-equilizer", &ieq, NULL);

    //checking the value set
    intelligent_equalizer_t *ineq = NULL;
    g_object_get(G_OBJECT(dap_), "intelligent-equilizer", &ineq, NULL);
    if (!ineq)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, ineq->ieq_en);
}

void MediaPlayerPrivate::IntelligentEqAmount(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    intelligent_equalizer_t ieq = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    ieq.ieq_set = static_cast<int32_t>(val);
    ieq.is_valid_ieq_set = 1;
    g_object_set(G_OBJECT(dap_), "intelligent-equilizer", &ieq, NULL);

    //checking the value set
    intelligent_equalizer_t *ineq = NULL;
    g_object_get(G_OBJECT(dap_), "intelligent-equilizer", &ineq, NULL);
    if (!ineq)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, ineq->ieq_set);
}

void MediaPlayerPrivate::VolumeLevelerAmount(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    volume_leveler_t vol_leveler = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    vol_leveler.volume_leveler_amount = static_cast<int32_t>(val);
    vol_leveler.is_valid_vol_lev_amt = 1;
    g_object_set(G_OBJECT(dap_), "volume-leveler", &vol_leveler, NULL);

    //checking the value set
    volume_leveler_t *vol = NULL;
    g_object_get(G_OBJECT(dap_), "volume-leveler", &vol, NULL);
    if (!vol)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, vol->volume_leveler_amount);
}

void MediaPlayerPrivate::VolumeLevelerInTarget(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    volume_leveler_t vol_leveler = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    vol_leveler.volume_leveler_in_target = val;
    vol_leveler.is_valid_vol_lev_in_target = 1;
    g_object_set(G_OBJECT(dap_), "volume-leveler", &vol_leveler, NULL);

    //checking the value set
    volume_leveler_t *vol = NULL;
    g_object_get(G_OBJECT(dap_), "volume-leveler", &vol, NULL);
    if (!vol)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, vol->volume_leveler_in_target);
}

void MediaPlayerPrivate::VolumeLevelerOutTarget(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    volume_leveler_t vol_leveler = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    vol_leveler.volume_leveler_out_target = val;
    vol_leveler.is_valid_vol_lev_out_target = 1;
    g_object_set(G_OBJECT(dap_), "volume-leveler", &vol_leveler, NULL);

    //checking the value set
    volume_leveler_t *vol = NULL;
    g_object_get(G_OBJECT(dap_), "volume-leveler", &vol, NULL);
    if (!vol)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, vol->volume_leveler_out_target);
}

void MediaPlayerPrivate::VolumeLevelerEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    volume_leveler_t vol_leveler = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    vol_leveler.volume_leveler_enable = val;
    vol_leveler.is_valid_vol_lev_en = 1;
    g_object_set(G_OBJECT(dap_), "volume-leveler", &vol_leveler, NULL);

    //checking the value set
    volume_leveler_t *vol = NULL;
    g_object_get(G_OBJECT(dap_), "volume-leveler", &vol, NULL);
    if (!vol)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, vol->volume_leveler_enable);
}

void MediaPlayerPrivate::DialogEnhancerEnable(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    dialog_enhancer_t de_var = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    de_var.dialog_enhancer_enable = val;
    de_var.is_valid_de_en = 1;
    g_object_set(G_OBJECT(dap_), "dialog-enhancer", &de_var, NULL);

    //checking the value set
    dialog_enhancer_t *dia = NULL;
    g_object_get(G_OBJECT(dap_), "dialog-enhancer", &dia, NULL);
    if (!dia)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, dia->dialog_enhancer_enable);
}

void MediaPlayerPrivate::DialogEnhancerAmount(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    dialog_enhancer_t de_var = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    de_var.dialog_enhance_amt = static_cast<int32_t>(val);
    de_var.is_valid_de_amt = 1;
    g_object_set(G_OBJECT(dap_), "dialog-enhancer", &de_var, NULL);
    ADK_LOG_INFO("%s, " LOGTAG " %s value set is : %d", app_name_.c_str(), __func__,
        de_var.dialog_enhance_amt);

    //checking the value set
    dialog_enhancer_t *dia = NULL;
    g_object_get(G_OBJECT(dap_), "dialog-enhancer", &dia, NULL);
    if (!dia)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, dia->dialog_enhance_amt);
}

void MediaPlayerPrivate::DialogEnhancerDuckingAmt(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    dialog_enhancer_t de_var = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    de_var.dialog_enhance_ducking_amt = static_cast<int32_t>(val);
    de_var.is_valid_de_ducking = 1;
    g_object_set(G_OBJECT(dap_), "dialog-enhancer", &de_var, NULL);
    ADK_LOG_INFO("%s, " LOGTAG " %s value set is : %d", app_name_.c_str(), __func__,
        de_var.dialog_enhance_ducking_amt);

    //checking the value set
    dialog_enhancer_t *dia = NULL;
    g_object_get(G_OBJECT(dap_), "dialog-enhancer", &dia, NULL);
    if (!dia)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, dia->dialog_enhance_ducking_amt);
}

void MediaPlayerPrivate::MiDialogEnhancerEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    media_intelligence_t mi = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    mi.mi_dialog_enhancer_en = val;
    mi.is_valid_mi_dialog_enhancer = 1;
    g_object_set(G_OBJECT(dap_), "media-intelligence", &mi, NULL);

    //checking the value set
    media_intelligence_t *media = NULL;
    g_object_get(G_OBJECT(dap_), "media-intelligence", &media, NULL);
    if (!media)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, media->mi_dialog_enhancer_en);
}

void MediaPlayerPrivate::MiVolLevelerEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    media_intelligence_t mi = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    mi.mi_vol_leveler_en = val;
    mi.is_valid_mi_vol_leveler = 1;
    g_object_set(G_OBJECT(dap_), "media-intelligence", &mi, NULL);

    //checking the value set
    media_intelligence_t *media = NULL;
    g_object_get(G_OBJECT(dap_), "media-intelligence", &media, NULL);
    if (!media)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, media->mi_vol_leveler_en);
}

void MediaPlayerPrivate::MiIeqEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    media_intelligence_t mi = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    mi.mi_ieq_en = val;
    mi.is_valid_mi_ieq = 1;
    g_object_set(G_OBJECT(dap_), "media-intelligence", &mi, NULL);

    //checking the value set
    media_intelligence_t *media = NULL;
    g_object_get(G_OBJECT(dap_), "media-intelligence", &media, NULL);
    if (!media)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, media->mi_ieq_en);
}

void MediaPlayerPrivate::MiSurroundBoostEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    media_intelligence_t mi = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    mi.mi_surround_boost_en = val;
    mi.is_valid_mi_surround_boost = 1;
    g_object_set(G_OBJECT(dap_), "media-intelligence", &mi, NULL);

    //checking the value set
    media_intelligence_t *media = NULL;
    g_object_get(G_OBJECT(dap_), "media-intelligence", &media, NULL);
    if (!media)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, media->mi_surround_boost_en);
}

void MediaPlayerPrivate::BassEnhancerEnable(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    bass_enhancer_t bass_enhancer = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    bass_enhancer.bass_enhancer_enable = val;
    bass_enhancer.is_valid_bass_enhancer_enable = 1;
    g_object_set(G_OBJECT(dap_), "bass-enhancer", &bass_enhancer, NULL);

    //checking the value set
    bass_enhancer_t *bass = NULL;
    g_object_get(G_OBJECT(dap_), "bass-enhancer", &bass, NULL);
    if (!bass)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, bass->bass_enhancer_enable);
}

void MediaPlayerPrivate::BassEnhancerWidthSet(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    bass_enhancer_t bass_enhancer = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    bass_enhancer.bass_enhancer_width_set = val;
    bass_enhancer.is_valid_bass_enhancer_width_set = 1;
    g_object_set(G_OBJECT(dap_), "bass-enhancer", &bass_enhancer, NULL);

    //checking the value set
    bass_enhancer_t *bass = NULL;
    g_object_get(G_OBJECT(dap_), "bass-enhancer", &bass, NULL);
    if (!bass)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, bass->bass_enhancer_width_set);
}

void MediaPlayerPrivate::BassEnhancerCutoffFreq(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    bass_enhancer_t bass_enhancer = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    bass_enhancer.bass_enhancer_cutoff_freq = val;
    bass_enhancer.is_valid_bass_enhancer_cutoff_freq = 1;
    g_object_set(G_OBJECT(dap_), "bass-enhancer", &bass_enhancer, NULL);

    //checking the value set
    bass_enhancer_t *bass = NULL;
    g_object_get(G_OBJECT(dap_), "bass-enhancer", &bass, NULL);
    if (!bass)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, bass->bass_enhancer_cutoff_freq);
}

void MediaPlayerPrivate::BassEnhancerBoostSet(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    bass_enhancer_t bass_enhancer = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    bass_enhancer.bass_enhancer_boost_set = val;
    bass_enhancer.is_valid_bass_enhancer_boost_set = 1;
    g_object_set(G_OBJECT(dap_), "bass-enhancer", &bass_enhancer, NULL);

    //checking the value set
    bass_enhancer_t *bass = NULL;
    g_object_get(G_OBJECT(dap_), "bass-enhancer", &bass, NULL);
    if (!bass)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, bass->bass_enhancer_boost_set);
}

void MediaPlayerPrivate::RegulatorEnable(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    audio_regulator_t audio_reg = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    audio_reg.regulator_enable = val;
    audio_reg.is_valid_regulator_enable = 1;
    g_object_set(G_OBJECT(dap_), "audio-regulator", &audio_reg, NULL);

    //checking the value set
    audio_regulator_t *reg = NULL;
    g_object_get(G_OBJECT(dap_), "audio-regulator", &reg, NULL);
    if (!reg)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, reg->regulator_enable);
}

void MediaPlayerPrivate::RegulatorSpeakerDistEnable(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    audio_regulator_t audio_reg = {0};
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    audio_reg.regulator_speaker_dist_enable = val;
    audio_reg.is_valid_regulator_speaker_dist_enable = 1;
    g_object_set(G_OBJECT(dap_), "audio-regulator", &audio_reg, NULL);

    //checking the value set
    audio_regulator_t *reg = NULL;
    g_object_get(G_OBJECT(dap_), "audio-regulator", &reg, NULL);
    if (!reg)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, reg->regulator_speaker_dist_enable);
}

void MediaPlayerPrivate::RegulatorRelaxationAmount(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    audio_regulator_t audio_reg = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    audio_reg.regulator_relaxation_amount = static_cast<int32_t>(val);
    audio_reg.is_valid_regulator_relaxation_amount = 1;
    g_object_set(G_OBJECT(dap_), "audio-regulator", &audio_reg, NULL);

    //checking the value set
    audio_regulator_t *reg = NULL;
    g_object_get(G_OBJECT(dap_), "audio-regulator", &reg, NULL);
    if (!reg)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, reg->regulator_relaxation_amount);
}

void MediaPlayerPrivate::RegulatorTimbrePreservation(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    audio_regulator_t audio_reg = {0};
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    audio_reg.regulator_timbre_preservation = static_cast<int32_t>(val);
    audio_reg.is_valid_regulator_timbre_preservation = 1;
    g_object_set(G_OBJECT(dap_), "audio-regulator", &audio_reg, NULL);

    //checking the value set
    audio_regulator_t *reg = NULL;
    g_object_get(G_OBJECT(dap_), "audio-regulator", &reg, NULL);
    if (!reg)
        ADK_LOG_INFO("%s, " LOGTAG " %s could not extract value", app_name_.c_str(), __func__);
    else
        ADK_LOG_INFO("%s, " LOGTAG " %s value extracted after set is : %d", app_name_.c_str(), __func__, reg->regulator_timbre_preservation);
}

void MediaPlayerPrivate::DapVlampEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    dap_props.dynamic_params.b_vlamp = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s, value of dap_props.dynamic_params.b_vlamp is %d",
        app_name_.c_str(), __func__, dap_props.dynamic_params.b_vlamp);
}

void MediaPlayerPrivate::SetAudioSphereStrength(void *value) {
    GstStructure *effect_params, *paramdata;
    uint32_t topoid = 0;
    std::string uuid = adk::mediaplayerlib::kPAAudioSphereUUID;
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    g_print("creating paramdata structure \n");

    paramdata = gst_structure_new(
        "paramvalues",
        "strength_1", G_TYPE_CHAR, val,
        "strength_2", G_TYPE_CHAR, (val >> 8) & 0xff,
        "strength_3", G_TYPE_CHAR, (val >> 16) & 0xff,
        "strength_4", G_TYPE_CHAR, (val >> 24) & 0xff,
        NULL);
    /* EffectParamsBoxed="audiosphere,uuid=(string)184e62ab-2d19-4364-9d1b-c0a40733866c,paramid=1,datasize=4,paramdata=(GstStructure)\"paramvalues,strength=(int)4\"" */
    g_print("creating effect_params structure\n");
    effect_params = gst_structure_new(
        "audiosphere",
        "uuid", G_TYPE_STRING, adk::mediaplayerlib::kPAAudioSphereUUID,
        "paramid", G_TYPE_INT, 1,
        "datasize", G_TYPE_INT, 4,
        "paramdata", GST_TYPE_STRUCTURE, paramdata,
        NULL);

    for (auto itr = PluginNameToElement.begin(); itr != PluginNameToElement.end(); ++itr) {
        // Checking if the Plugin name has prefix as "adsppostproc"
        if (itr->first.find(adk::mediaplayerlib::kADspPostProc) == 0) {
            g_object_get (G_OBJECT (itr->second), "TopologyId", &topoid, NULL);
            for (auto it = dsp_topos_.begin(); it != dsp_topos_.end(); it++) {
                if(topoid == it->topoid) {
                    for (auto eff_it = it->effect_modules.begin(); eff_it != it->effect_modules.end(); eff_it++) {
                        if (!strcmp(uuid.c_str(), eff_it->uuid_str)) {
                            ADK_LOG_INFO(LOGTAG " setting Strength property for plugin with TopologyID:0x%08x", topoid);
                            GST_DEBUG_OBJECT(itr->second, " setting Strength property for plugin with TopologyID:0x%08x", topoid);
                            g_object_set (G_OBJECT (itr->second), "EffectParamsBoxed", effect_params, NULL);
                            ADK_LOG_DEBUG(LOGTAG " set done");
                        }
                    }
                }
            }
        }
    }
    gst_structure_free(paramdata);
    gst_structure_free(effect_params);
}

void MediaPlayerPrivate::ADSPPostProcHelper(std::string key, void *value) {
    if (key.empty() || !value) {
        ADK_LOG_ERROR(LOGTAG
            " %s :: Line %d, key is null \n or value is null",
            __func__, __LINE__);
        return;
    }
    std::string uuid;
    uint32_t paramid = 0;
    uint16_t datasize = 0;
    GstStructure *effect_params = NULL, *paramdata = NULL;
    uint32_t topoid = 0;

    ADK_LOG_INFO("key: %s", key.c_str());
    if (key == "XOverFilterEnable") {
        audproc_xover_enable_param_t data = {0};
        char *data_ptr = (char*) &data;
        data.enable = (uint16_t) *static_cast<int32_t *>(value);
        uuid = adk::mediaplayerlib::kPAXOverUUID;
        paramid = 0; // MELODXOVER_PARAM_ENABLE
        datasize = 4;
        paramdata = gst_structure_new(
            "paramvalues",
            "enable_1", G_TYPE_CHAR, data_ptr[0],
            "enable_2", G_TYPE_CHAR, data_ptr[1],
            "reserved_1", G_TYPE_CHAR, data_ptr[2],
            "reserved_2", G_TYPE_CHAR, data_ptr[3],
            NULL);
    } else if (key == "MultiBandLimiterEnable") {
        audproc_multibandlimiter_enable_param_t data = {0};
        char *data_ptr = (char*) &data;
        data.enable = (uint16_t) *static_cast<int32_t *>(value);
        uuid = adk::mediaplayerlib::kPAMultiBandLimiterUUID;
        paramid = 0; // MELODMULTIBANDLIMITER_PARAM_ENABLE
        datasize = 4;
        paramdata = gst_structure_new(
            "paramvalues",
            "enable_1", G_TYPE_CHAR, data_ptr[0],
            "enable_2", G_TYPE_CHAR, data_ptr[1],
            "reserved_1", G_TYPE_CHAR, data_ptr[2],
            "reserved_2", G_TYPE_CHAR, data_ptr[3],
            NULL);
    } else if (key == "VoicePlusEnable") {
        audproc_voiceplus_enable_param_t data = {0};
        char *data_ptr = (char*) &data;
        data.enable = (uint16_t) *static_cast<int32_t *>(value);
        uuid = adk::mediaplayerlib::kPAVoicePlusUUID;
        paramid = 0; // MELODVOICEPLUS_PARAM_ENABLE
        datasize = 4;
        paramdata = gst_structure_new(
            "paramvalues",
            "enable_1", G_TYPE_CHAR, data_ptr[0],
            "enable_2", G_TYPE_CHAR, data_ptr[1],
            "reserved_1", G_TYPE_CHAR, data_ptr[2],
            "reserved_2", G_TYPE_CHAR, data_ptr[3],
            NULL);
    } else if (key == "VoicePlusEffectStrength") {
        audproc_voiceplus_setup_param_t data = {0};
        char *data_ptr = (char*) &data;
        data.effectStrength = *static_cast<uint16_t *>(value);
        uuid = adk::mediaplayerlib::kPAVoicePlusUUID;
        paramid = 1; // MELODVOICEPLUS_PARAM_SETUP
        datasize = 12;
        paramdata = gst_structure_new(
            "paramvalues",
            "speechDetect_1", G_TYPE_CHAR, data_ptr[0],
            "speechDetect_2", G_TYPE_CHAR, data_ptr[1],
            "effectStrength_1", G_TYPE_CHAR, data_ptr[2],
            "effectStrength_2", G_TYPE_CHAR, data_ptr[3],
            "effectScaleLR_1", G_TYPE_CHAR, data_ptr[4],
            "effectScaleLR_2", G_TYPE_CHAR, data_ptr[5],
            "effectScaleC_1", G_TYPE_CHAR, data_ptr[6],
            "effectScaleC_2", G_TYPE_CHAR, data_ptr[7],
            "centerGain_1", G_TYPE_CHAR, data_ptr[8],
            "centerGain_2", G_TYPE_CHAR, data_ptr[9],
            "fcMin_1", G_TYPE_CHAR, data_ptr[10],
            "fcMin_2", G_TYPE_CHAR, data_ptr[11],
            NULL);
    } else if (key == "BassPlusEnable") {
        audproc_bassplus_enable_param_t data;
        data.enable = (uint16_t)  *static_cast<int32_t *>(value);
        char *data_ptr = (char*) &data;
        uuid = adk::mediaplayerlib::kPABassPlusUUID;
        paramid = 0; // MELODBASSPLUS_PARAM_ENABLE
        datasize = 4;
        paramdata = gst_structure_new(
            "paramvalues",
            "enable_1", G_TYPE_CHAR, data_ptr[0],
            "enable_2", G_TYPE_CHAR, data_ptr[1],
            "reserved_1", G_TYPE_CHAR, data_ptr[2],
            "reserved_2", G_TYPE_CHAR, data_ptr[3],
            NULL);
    } else if (key == "BassPlusBassContent") {
        audproc_bassplus_setup_param_t setup_params = {0};
        char *data_ptr = (char*) &setup_params;
        setup_params.bass_content = *static_cast<uint16_t *>(value);

        uuid = adk::mediaplayerlib::kPABassPlusUUID;
        paramid = 1; // MELODBASSPLUS_PARAM_SETUP
        datasize = 12;
        paramdata = gst_structure_new(
            "paramvalues",
            "center_freq_1", G_TYPE_CHAR, data_ptr[0],
            "center_freq_2", G_TYPE_CHAR, data_ptr[1],
            "ref_level_1", G_TYPE_CHAR, data_ptr[2],
            "ref_level_2", G_TYPE_CHAR, data_ptr[3],
            "max_dynamic_gain_1", G_TYPE_CHAR, data_ptr[4],
            "max_dynamic_gain_2", G_TYPE_CHAR, data_ptr[5],
            "bass_content_1", G_TYPE_CHAR, data_ptr[6],
            "bass_content_2", G_TYPE_CHAR, data_ptr[7],
            "harmonic_content_1", G_TYPE_CHAR, data_ptr[8],
            "harmonic_content_2", G_TYPE_CHAR, data_ptr[9],
            "reserved_1", G_TYPE_CHAR, data_ptr[10],
            "reserved_2", G_TYPE_CHAR, data_ptr[11],
            NULL);
    } else if (key == "BassPlusHarmonicsContent") {
        audproc_bassplus_setup_param_t setup_params = {0};
        char *data_ptr = (char*) &setup_params;
        setup_params.harmonic_content = *static_cast<uint16_t *>(value);
        uuid = adk::mediaplayerlib::kPABassPlusUUID;
        paramid = 1; // MELODBASSPLUS_PARAM_SETUP
        datasize = 12;
        uint32_t val = *static_cast<uint16_t *>(value);
        paramdata = gst_structure_new(
            "paramvalues",
            "center_freq_1", G_TYPE_CHAR, data_ptr[0],
            "center_freq_2", G_TYPE_CHAR, data_ptr[1],
            "ref_level_1", G_TYPE_CHAR, data_ptr[2],
            "ref_level_2", G_TYPE_CHAR, data_ptr[3],
            "max_dynamic_gain_1", G_TYPE_CHAR, data_ptr[4],
            "max_dynamic_gain_2", G_TYPE_CHAR, data_ptr[5],
            "bass_content_1", G_TYPE_CHAR, data_ptr[6],
            "bass_content_2", G_TYPE_CHAR, data_ptr[7],
            "harmonic_content_1", G_TYPE_CHAR, data_ptr[8],
            "harmonic_content_2", G_TYPE_CHAR, data_ptr[9],
            "reserved_1", G_TYPE_CHAR, data_ptr[10],
            "reserved_2", G_TYPE_CHAR, data_ptr[11],
            NULL);
    } else {
        ADK_LOG_WARNING(LOGTAG " This property not handled: %s", key.c_str());
        return;
    }

    /* EffectParamsBoxed="audiosphere,uuid=(string)184e62ab-2d19-4364-9d1b-c0a40733866c,paramid=1,datasize=4,paramdata=(GstStructure)\"paramvalues,strength=(int)4\"" */
    g_print("creating effect_params structure\n");
    effect_params = gst_structure_new(
        "snaketopo",
        "uuid", G_TYPE_STRING, uuid.c_str(),
        "paramid", G_TYPE_INT, paramid,
        "datasize", G_TYPE_INT, datasize,
        "paramdata", GST_TYPE_STRUCTURE, paramdata,
        NULL);
    // IsPPElementPresent
    for (auto itr = PluginNameToElement.begin(); itr != PluginNameToElement.end(); ++itr) {
        // Checking if the Plugin name has prefix as "adsppostproc"
        if (itr->first.find(adk::mediaplayerlib::kADspPostProc) == 0) {
            g_object_get (G_OBJECT (itr->second), "TopologyId", &topoid, NULL);
            for (auto it = dsp_topos_.begin(); it != dsp_topos_.end(); it++) {
                if(topoid == it->topoid) {
                    for (auto eff_it = it->effect_modules.begin(); eff_it != it->effect_modules.end(); eff_it++) {
                        if (!strcmp(uuid.c_str(), eff_it->uuid_str)) {
                            ADK_LOG_INFO(LOGTAG " setting %s property for plugin with TopologyID:0x%08x", key.c_str(), topoid);
                            GST_DEBUG_OBJECT(itr->second, " setting %s property for plugin with TopologyID:0x%08x", key.c_str(), topoid);
                            g_object_set (G_OBJECT (itr->second), "EffectParamsBoxed", effect_params, NULL);
                            ADK_LOG_DEBUG(LOGTAG " set done");
                        }
                    }
                }
            }
        }
    }
    gst_structure_free(paramdata);
    gst_structure_free(effect_params);
    ADK_LOG_DEBUG(LOGTAG " Done setting property for adsppostproc");
}

void MediaPlayerPrivate::HeightFilterEn(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    int32_t val = *static_cast<int32_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s value is : %d", app_name_.c_str(), __func__, val);
    int32_t height_filter_mode;
    ADK_LOG_INFO("%s, " LOGTAG " %s dap_props.static_params.speakers is : %d, AR_SPEAKER_HEIGHTS_MASK is : %d, dap_props.static_params.virt_mode is : %d", app_name_.c_str(), __func__, dap_props.static_params.speakers, AR_SPEAKER_HEIGHTS_MASK, dap_props.static_params.virt_mode);

    if (val) {
        if (dap_props.static_params.speakers & AR_SPEAKER_HEIGHTS_MASK)
            height_filter_mode = QAP_DAP_CPDP_HEIGHT_FILTER_UP_FIRING;
        else if (dap_props.static_params.virt_mode)
            height_filter_mode = QAP_DAP_CPDP_HEIGHT_FILTER_FRONT_FIRING;
    } else {
        height_filter_mode = QAP_DAP_CPDP_HEIGHT_FILTER_DISABLED;
    }
    g_object_set(G_OBJECT(dap_), "height-filter", height_filter_mode, NULL);
    ADK_LOG_INFO("%s, " LOGTAG " %s height-filter of dap is set to : %d", app_name_.c_str(),
        __func__, height_filter_mode);
}

void MediaPlayerPrivate::VolumeModelerCalibrationVmCal(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    double val = *static_cast<double *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s, value provided is : %f", app_name_.c_str(), __func__, val);
    val = val * (1 << QAP_DAP_CPDP_VOLUME_MODELER_CALIBRATION_FRAC_BITS);
    int32_t volume_modeler_calibration = static_cast<int32_t>(val);
    g_object_set(G_OBJECT(dap_), "volume-modeler-calibration", volume_modeler_calibration, NULL);
    int val_get;
    g_object_get(G_OBJECT(dap_), "volume-modeler-calibration", &val_get, NULL);
    ADK_LOG_INFO("%s, " LOGTAG " %s, value being set : %d, value extracted after set : %d",
        app_name_.c_str(), __func__, volume_modeler_calibration, val_get);
}

void MediaPlayerPrivate::SetDapMode(void *value) {
    uint8_t val = *static_cast<uint8_t *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s, mode value is : %d", app_name_.c_str(), __func__, val);
    int32_t mode = static_cast<int32_t>(val);
    if (mode > DATMOS_DAP_CUSTOM_D) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s, incorrect mode setting", app_name_.c_str(), __func__);
    } else if (mode > DATMOS_DAP_OFF && !dap_props.static_params.xml_file_success) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s, This mode requires xml file", app_name_.c_str(), __func__);
    } else {
        GstElement *dap = IsPPElementPresent(adk::mediaplayerlib::kDap);
        if (!dap) {
            ADK_LOG_ERROR("%s, " LOGTAG " %s, dap is not present", app_name_.c_str(), __func__);
            return;
        }
        dap_props.dynamic_params.mode = mode;
        g_object_set(G_OBJECT(dap), "dap-profile", mode, NULL);

        if (!dap_props.static_params.xml_file_success) {
            volume_leveler_t volume = {0};
            int volume_modeler_calibration;
            intelligent_equalizer_t ieq = {0};
            dialog_enhancer_t de_var = {0};
            media_intelligence_t mi = {0};
            audio_regulator_t reg = {0};

            switch (mode) {
                case DATMOS_DAP_MOVIE:
                    ADK_LOG_INFO("%s, " LOGTAG " %s, DAP params set to MOVIE mode", app_name_.c_str(), __func__);
                    dap_props.dynamic_params.surround_boost = 48;
                    dap_props.dynamic_params.volume_leveler_en = 1;
                    volume.volume_leveler_enable = 1;
                    volume.is_valid_vol_lev_en = 1;
                    dap_props.dynamic_params.volume_leveler_amount = 3;
                    volume.volume_leveler_amount = 3;
                    volume.is_valid_vol_lev_amt = 1;
                    dap_props.dynamic_params.b_volume_modeler = 1;
                    dap_props.dynamic_params.vmcal = 0.0;
                    dap_props.dynamic_params.intelligent_equalizer_en = 0;
                    dap_props.dynamic_params.intelligent_equalizer_amount = 0;
                    ieq.ieq_en = 0;
                    ieq.is_valid_ieq_en = 1;
                    dap_props.dynamic_params.b_dialog_enhancer = 1;
                    dap_props.dynamic_params.dialog_enhancer_amount = 3;
                    dap_props.dynamic_params.dialog_enhancer_ducking = 0;
                    de_var.dialog_enhancer_enable = 1;
                    de_var.is_valid_de_en = 1;
                    de_var.dialog_enhance_amt = 3;
                    de_var.is_valid_de_amt = 1;
                    de_var.dialog_enhance_ducking_amt = 0;
                    de_var.is_valid_de_ducking = 1;
                    dap_props.dynamic_params.vol_max_boost = QAP_DAP_CPDP_VOLMAX_BOOST_MIN;
                    break;

                case DATMOS_DAP_MUSIC:
                    ADK_LOG_INFO("%s, " LOGTAG " %s, DAP params set to MUSIC mode", app_name_.c_str(), __func__);
                    dap_props.dynamic_params.surround_boost = 0;
                    dap_props.dynamic_params.volume_leveler_en = 1;
                    volume.volume_leveler_enable = 1;
                    volume.is_valid_vol_lev_en = 1;
                    dap_props.dynamic_params.volume_leveler_amount = 0;
                    volume.volume_leveler_amount = 0;
                    volume.is_valid_vol_lev_amt = 1;
                    dap_props.dynamic_params.b_volume_modeler = 1;
                    dap_props.dynamic_params.vmcal = 0.0;
                    dap_props.dynamic_params.intelligent_equalizer_en = 1;
                    dap_props.dynamic_params.intelligent_equalizer_amount = 6;
                    ieq.ieq_en = 1;
                    ieq.is_valid_ieq_en = 1;
                    ieq.ieq_set = 6;
                    ieq.is_valid_ieq_set = 1;
                    dap_props.dynamic_params.b_dialog_enhancer = 0;
                    dap_props.dynamic_params.dialog_enhancer_amount = 0;
                    dap_props.dynamic_params.dialog_enhancer_ducking = 0;
                    de_var.dialog_enhancer_enable = 0;
                    de_var.is_valid_de_en = 1;
                    de_var.dialog_enhance_amt = 0;
                    de_var.is_valid_de_amt = 1;
                    de_var.dialog_enhance_ducking_amt = 0;
                    de_var.is_valid_de_ducking = 1;
                    dap_props.dynamic_params.vol_max_boost = QAP_DAP_CPDP_VOLMAX_BOOST_MIN;
                    break;

                case DATMOS_DAP_NIGHT:
                    ADK_LOG_INFO("%s, " LOGTAG " %s, DAP params set to NIGHT mode", app_name_.c_str(), __func__);
                    dap_props.dynamic_params.surround_boost = 0;
                    dap_props.dynamic_params.volume_leveler_en = 1;
                    volume.volume_leveler_enable = 1;
                    volume.is_valid_vol_lev_en = 1;
                    dap_props.dynamic_params.volume_leveler_amount = 7;
                    volume.volume_leveler_amount = 7;
                    volume.is_valid_vol_lev_amt = 1;
                    dap_props.dynamic_params.b_volume_modeler = 1;
                    dap_props.dynamic_params.vmcal = 0.0;
                    dap_props.dynamic_params.intelligent_equalizer_en = 0;
                    dap_props.dynamic_params.intelligent_equalizer_amount = 0;
                    ieq.ieq_en = 0;
                    ieq.is_valid_ieq_en = 1;
                    dap_props.dynamic_params.b_dialog_enhancer = 1;
                    dap_props.dynamic_params.dialog_enhancer_amount = 7;
                    dap_props.dynamic_params.dialog_enhancer_ducking = 0;
                    de_var.dialog_enhancer_enable = 1;
                    de_var.is_valid_de_en = 1;
                    de_var.dialog_enhance_amt = 7;
                    de_var.is_valid_de_amt = 1;
                    de_var.dialog_enhance_ducking_amt = 0;
                    de_var.is_valid_de_ducking = 1;
                    dap_props.dynamic_params.vol_max_boost = QAP_DAP_CPDP_VOLMAX_BOOST_MIN;
                    break;

                case DATMOS_DAP_OFF:
                    ADK_LOG_INFO("%s, " LOGTAG " %s, DAP params set to OFF mode", app_name_.c_str(), __func__);
                default:
                    dap_props.dynamic_params.surround_boost = 0;
                    dap_props.dynamic_params.volume_leveler_en = 0;
                    volume.volume_leveler_enable = 0;
                    volume.is_valid_vol_lev_en = 1;
                    dap_props.dynamic_params.volume_leveler_amount = 0;
                    volume.volume_leveler_amount = 0;
                    volume.is_valid_vol_lev_amt = 1;
                    dap_props.dynamic_params.b_volume_modeler = 0;
                    dap_props.dynamic_params.vmcal = 0.0;
                    dap_props.dynamic_params.intelligent_equalizer_en = 0;
                    dap_props.dynamic_params.intelligent_equalizer_amount = 0;
                    ieq.ieq_en = 0;
                    ieq.is_valid_ieq_en = 1;
                    dap_props.dynamic_params.b_dialog_enhancer = 0;
                    dap_props.dynamic_params.dialog_enhancer_amount = 0;
                    dap_props.dynamic_params.dialog_enhancer_ducking = 0;
                    de_var.dialog_enhancer_enable = 0;
                    de_var.is_valid_de_en = 1;
                    de_var.dialog_enhance_amt = 0;
                    de_var.is_valid_de_amt = 1;
                    de_var.dialog_enhance_ducking_amt = 0;
                    de_var.is_valid_de_ducking = 1;
                    dap_props.dynamic_params.vol_max_boost = QAP_DAP_CPDP_VOLMAX_BOOST_DEFAULT;
                    break;
            }

            g_object_set(G_OBJECT(dap), "surround-boost", dap_props.dynamic_params.surround_boost, NULL);
            g_object_set(G_OBJECT(dap), "volume-modeler-enable", dap_props.dynamic_params.b_volume_modeler, NULL);
            volume_modeler_calibration = (int)(dap_props.dynamic_params.vmcal
                * (1 << QAP_DAP_CPDP_VOLUME_MODELER_CALIBRATION_FRAC_BITS));
            g_object_set(G_OBJECT(dap), "volume-modeler-calibration", volume_modeler_calibration, NULL);
            g_object_set(G_OBJECT(dap), "intelligent-equilizer", &ieq, NULL);
            g_object_set(G_OBJECT(dap), "dialog-enhancer", &de_var, NULL);
            g_object_set(G_OBJECT(dap), "volume-boost", dap_props.dynamic_params.vol_max_boost, NULL);

            /* The following properties have the same values for all modes, but are reset every time a mode is changed*/
            dap_props.dynamic_params.volume_leveler_in_target = QAP_DAP_LEVELER_IN_TARGET_DOLBY;
            volume.volume_leveler_in_target = QAP_DAP_LEVELER_IN_TARGET_DOLBY;
            volume.is_valid_vol_lev_in_target = 1;
            volume.volume_leveler_out_target =
                dap_props.dynamic_params.b_vlamp ? QAP_DAP_CPDP_VOLUME_LEVELER_OUT_TARGET_DEFAULT : QAP_DAP_LEVELER_OUT_TARGET_DOLBY_NO_AMP;
            dap_props.dynamic_params.volume_leveler_out_target = volume.volume_leveler_out_target;
            volume.is_valid_vol_lev_out_target = 1;
            g_object_set(G_OBJECT(dap), "volume-leveler", &volume, NULL);

            dap_props.dynamic_params.b_surroundmode = true;
            g_object_set(G_OBJECT(dap), "surround-decoder-enable", dap_props.dynamic_params.b_surroundmode, NULL);
            dap_props.dynamic_params.b_surroundcenterspread = false;
            g_object_set(G_OBJECT(dap), "surround-decoder-center-spreading-enable", dap_props.dynamic_params.b_surroundcenterspread, NULL);

            dap_props.dynamic_params.pregain = QAP_DAP_CPDP_PREGAIN_DEFAULT;
            g_object_set(G_OBJECT(dap), "pregain", dap_props.dynamic_params.pregain, NULL);
            dap_props.dynamic_params.post_gain = QAP_DAP_CPDP_POSTGAIN_DEFAULT;
            g_object_set(G_OBJECT(dap), "post-gain", dap_props.dynamic_params.post_gain, NULL);
            dap_props.dynamic_params.system_gain = QAP_DAP_CPDP_SYSTEM_GAIN_DEFAULT;
            g_object_set(G_OBJECT(dap), "system-gain", dap_props.dynamic_params.system_gain, NULL);

            dap_props.dynamic_params.volume_cal_boost = QAP_DAP_CPDP_CALIBRATION_BOOST_DEFAULT;
            g_object_set(G_OBJECT(dap), "calibration-boost", dap_props.dynamic_params.volume_cal_boost, NULL);

            mi.mi_surround_boost_en = 1;
            mi.is_valid_mi_surround_boost = 1;
            g_object_set(G_OBJECT(dap), "media-intelligence", &mi, NULL);

            dap_props.dynamic_params.audio_regulator_en = 0;
            dap_props.dynamic_params.audio_regulator_relaxation_amount = QAP_DAP_CPDP_REGULATOR_RELAXATION_AMOUNT_DEFAULT;
            dap_props.dynamic_params.audio_regulator_speaker_dist_en = 0;
            dap_props.dynamic_params.audio_regulator_timbre_preservation = QAP_DAP_CPDP_REGULATOR_TP_AMOUNT_DEFAULT;
            reg.regulator_relaxation_amount = QAP_DAP_CPDP_REGULATOR_RELAXATION_AMOUNT_DEFAULT;
            reg.is_valid_regulator_relaxation_amount = 1;
            reg.regulator_timbre_preservation = QAP_DAP_CPDP_REGULATOR_TP_AMOUNT_DEFAULT;
            reg.is_valid_regulator_timbre_preservation = 1;
            g_object_set(G_OBJECT(dap), "audio-regulator", &reg, NULL);
        }
        UpdateVolumeRelatedPropsOnDapModeUpdate(mode);
    }
    return;
}

void MediaPlayerPrivate::DapStaticPropUpdate(std::string key, void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, property name is - %s", app_name_.c_str(),
        __func__, key.c_str());
    bool updated = true;

    if (key == "BassCutoffFreq") {
        dap_props.static_params.bass_cutoff = *(static_cast<int32_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.bass_cutoff);
    } else if (key == "BassExtractionEnable") {
        dap_props.static_params.b_bass_extraction_enable = *(static_cast<int32_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.b_bass_extraction_enable);
    } else if (key == "BassLfeGain") {
        dap_props.static_params.bass_lfe_gain = *(static_cast<int32_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.bass_lfe_gain);
    } else if (key == "FrontSpeakerAngle") {
        dap_props.static_params.front_angle = *(static_cast<uint8_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.front_angle);
    } else if (key == "HeightSpeakerAngle") {
        dap_props.static_params.height_angle = *(static_cast<uint8_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.height_angle);
    } else if (key == "RearHeightSpeakerAngle") {
        dap_props.static_params.rear_height_angle = *(static_cast<uint8_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.rear_height_angle);
    } else if (key == "RearSurroundSpeaker") {
        dap_props.static_params.rear_surr_angle = *(static_cast<uint8_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.rear_surr_angle);
    } else if (key == "SpeakerPresenceMask") {
        dap_props.static_params.updated_speakers = *(static_cast<uint64_t *>(value));
        spkr_mask_ = dap_props.static_params.updated_speakers;
        dap_props.static_params.is_speakers_updated = true;
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.updated_speakers);
    } else if (key == "SurroundSpeakerAngle") {
        dap_props.static_params.surr_angle = *(static_cast<uint8_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.surr_angle);
    } else if (key == "VirtualizationMode") {
        dap_props.static_params.virt_mode = *(static_cast<uint8_t *>(value));
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %d", app_name_.c_str(),
            __func__, dap_props.static_params.virt_mode);
    } else if (key == "XmlFile") {
        std::string s(static_cast<char *>(value));
        if (!s.empty()) {
            dap_props.static_params.xml_file_name = s;
        } else {
            ADK_LOG_ERROR("%s, " LOGTAG " %s, value is empty", app_name_.c_str(), __func__);
            if (!dap_props.static_params.xml_file_name.empty()) {
                dap_props.static_params.xml_file_name.clear();
            }
        }
        //strlcpy(dap_props.static_params.xml_file_name, value, MAX_XML_FILE_NAME_LENGTH);
        dap_props.static_params.xml_file_set = true;
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %s", app_name_.c_str(),
            __func__, dap_props.static_params.xml_file_name.c_str());
    } else if (key == "EndpointName") {
        std::string s(static_cast<char *>(value));
        if (!s.empty()) {
            dap_props.static_params.endpoint_name = s;
        } else {
            ADK_LOG_ERROR("%s, " LOGTAG " %s, value is empty", app_name_.c_str(), __func__);
            if (!dap_props.static_params.endpoint_name.empty()) {
                dap_props.static_params.endpoint_name.clear();
            }
        }
        //strlcpy(dap_props.static_params.endpoint_name, value, MAX_ENDPOINT_NAME_LENGTH);
        dap_props.static_params.endpoint_name_set = true;
        ADK_LOG_INFO("%s, " LOGTAG " %s, value is - %s", app_name_.c_str(),
            __func__, dap_props.static_params.endpoint_name.c_str());
    } else {
        ADK_LOG_INFO("%s, " LOGTAG " %s, property not being handled", app_name_.c_str(),
            __func__, key.c_str());
        updated = false;
    }

    if (updated) {
        dap_props.static_params.is_static_params_updated = true;
        bool res = RelaunchPipeline();
        if(!res){
            ADK_LOG_ERROR(LOGTAG " %s:%d Unable to relaunch pipeline\n", __func__, __LINE__);
        }
        else
            ADK_LOG_ERROR(LOGTAG " %s:%d Able to relaunch pipeline\n", __func__, __LINE__);
    }
}

void MediaPlayerPrivate::SoundxInMode(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG
                 " %s, Input mode is set based on caps negotiation when pipeline"
                 " is formed",
        app_name_.c_str(), __func__);
}

void MediaPlayerPrivate::SoundxOutMode(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, Output mode is set during Init time when pipeline is formed",
        app_name_.c_str(), __func__);
}

void MediaPlayerPrivate::McdMbhlIoMode(void *value) {
    ADK_LOG_INFO("%s, " LOGTAG
                 " %s, MCD-IO-mode depends on SoundX output mode"
                 "SoundX src caps sets the mcd-io-mode",
        app_name_.c_str(), __func__);
}
#endif

uint64_t MediaPlayerPrivate::GetGSTPipelineDelay() {
    return delay_fields.gst_pipeline_delay;
}

uint64_t MediaPlayerPrivate::GetTTPOffset() {
    return delay_fields.ttp_offset;
}

uint64_t MediaPlayerPrivate::GetTotalDelay() {
    //TODO: append src_delay only for LSS instance. Need to revisit this for other players e.g. bt-manager
    return delay_fields.gst_pipeline_delay + delay_fields.src_delay;
}

double MediaPlayerPrivate::GetDrift() {
    auto itr = PluginNameToElement.find(adk::mediaplayerlib::kDrift);

    if ((itr != PluginNameToElement.end()) && (itr->second)) {
        g_object_get(G_OBJECT(itr->second), "drift_value", &drift_value_, NULL);
    }
    return drift_value_;
}

uint64_t MediaPlayerPrivate::WalkPipeline(GstElement *elt, std::string indent) {
    uint64_t latency = 0;

    gchar *name_str = gst_element_get_name(elt);
    std::string name (name_str);
    std::string element_name = name + "/" + G_OBJECT_TYPE_NAME(elt);

    // Compute upstream latency
    GstIterator *iter = gst_element_iterate_sink_pads(elt);
    GValue item = G_VALUE_INIT;
    while (gst_iterator_next(iter, &item) == GST_ITERATOR_OK) {
        GstPad *sink_pad = GST_PAD(g_value_get_object(&item));

        GstPad *src_pad = gst_pad_get_peer(sink_pad);
        g_value_reset(&item);
        if (src_pad == nullptr) {
            ADK_LOG_DEBUG(LOGTAG "  %s # %s: sink pad not linked", indent.c_str(), element_name.c_str());
            continue;
        }

        while (GST_IS_PROXY_PAD(src_pad)) {
            // src_pad is really a "proxy1", and we have the following chain:
            //    sink_pad <--peer--> proxy1 <--internal--> proxy2 <--peer--> src_pad
            // where one of proxy1 or proxy2 is a GhostPad (which one depends
            // if we are going in-to or out-of a GstBin)
            GstProxyPad *proxy1 = GST_PROXY_PAD(src_pad);
            src_pad = nullptr;

            GstProxyPad *proxy2 = gst_proxy_pad_get_internal(proxy1);
            gst_object_unref(proxy1);
            if (proxy2 == nullptr) {
                ADK_LOG_DEBUG(LOGTAG "  %s # %s: proxy pad without internal", indent.c_str(), element_name.c_str());
                continue;
            }

            src_pad = gst_pad_get_peer(GST_PAD(proxy2));
            gst_object_unref(proxy2);
            if (src_pad == nullptr) {
                ADK_LOG_DEBUG(LOGTAG "  %s # %s: second proxy not linked", indent.c_str(), element_name.c_str());
                continue;
            }
        }

        GstElement *upstream = gst_pad_get_parent_element(src_pad);
        gst_object_unref(src_pad);
        if (upstream == nullptr) {
            ADK_LOG_DEBUG(LOGTAG "  %s # %s: source pad without parent", indent.c_str(), element_name.c_str());
            continue;
        }

        latency = std::max(latency, WalkPipeline(upstream, indent + "  "));

        gst_object_unref(upstream);
    }
    g_value_unset(&item);
    // To handle the multi-instance availability for Snake Topology plugin
    if (name.rfind(adk::mediaplayerlib::kADspPostProc, 0) == 0) {
        name = adk::mediaplayerlib::kADspPostProc;
    }

    // To handle the multi-instance availability for avdec decoder plugin
    if(name.rfind(adk::mediaplayerlib::kAacDecoder, 0) == 0){
        name = adk::mediaplayerlib::kAacDecoder;
    }
    // Add this element latency
    auto delay_iter = delay_map_.find(name);

    if (delay_iter == delay_map_.end()) {
        ADK_LOG_DEBUG(LOGTAG "  %s - %s: delay = %" PRIu64 " (no delay function)", indent.c_str(), element_name.c_str(), latency);
    } else if (!delay_iter->second) {
        // No delay function => assume 0
        ADK_LOG_DEBUG(LOGTAG "  %s - %s: delay = %" PRIu64 " (+0)", indent.c_str(), element_name.c_str(), latency);
    } else {
        uint64_t element_delay = delay_iter->second(elt);
        latency += element_delay;
        ADK_LOG_DEBUG(LOGTAG "  %s - %s: delay = %" PRIu64 " (+%" PRIu64 ")", indent.c_str(), element_name.c_str(), latency, element_delay);
    }

    g_free(name_str);
    gst_iterator_free(iter);
    return latency;
}

void MediaPlayerPrivate::UpdatePipelineDelay() {
    uint64_t pipeline_delay = 0;

    ADK_LOG_DEBUG(LOGTAG " Computing pipeline latency:");

    // TODO(jbing): need to clean up the code so that it's easy to know which
    // PA sink is used
    GstElement *pa_sink;
    if (is_live_src_ && (bin_ele_stacks_.pipeline_stack.size() > 0)) {
        // Livesource
        pa_sink = bin_ele_stacks_.pipeline_stack.top();
    } else {
        // Non-livesource (pulsesink is either PulseSink or PulseDirectSink)
        pa_sink = pulsesink_;
    }
    g_assert(pa_sink != nullptr);

    pipeline_delay = WalkPipeline(pa_sink, "");
    if(delay_fields.margin_high_needed){
        pipeline_delay += std::ceil(pipeline_delay * LATENCY_MARGIN_HIGH);
    } else {
        pipeline_delay += std::ceil(pipeline_delay * LATENCY_MARGIN);
    }
    if (pipeline_delay != delay_fields.gst_pipeline_delay) {
        ADK_LOG_INFO(LOGTAG " Pipeline latency (changed): %" PRIu64, pipeline_delay);
        delay_fields.gst_pipeline_delay = pipeline_delay;

#if defined BASEMACHINE_qcs40x || defined BASEMACHINE_IPQx
        EmitPropertyChangeSignal("GSTPipelineDelay");
#endif
        // if (onTotalPipelineDelayChange) {
        //     onTotalPipelineDelayChange(GetTotalDelay());
        // }
    } else {
        ADK_LOG_INFO(LOGTAG " Decode latency (unchanged): %" PRIu64, pipeline_delay);
    }
}

MediaPlayerPrivate::DTable MediaPlayerPrivate::GetDecPropMatchTable(decoder_t decoder) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    if (dec_prop_match.find(decoder) != dec_prop_match.end()) {
        return dec_prop_match[decoder];
    }
    ADK_LOG_ERROR("%s, " LOGTAG " %s could not find the Table for the decoder : %d",
        app_name_.c_str(), __func__, decoder);
    return {};
}

GstElement *MediaPlayerPrivate::IsDecoderAvailable(decoder_t decoder) {
    GstElement *elem = NULL;
    gchar *st = NULL;
    switch (decoder) {
#ifdef MELOD_DOLBY_PP_PLUGINS
        case DDP: {
            g_object_get(G_OBJECT(livesrc_decoders_.ddpdec), "name", &st, NULL);
            if (std::string(st) == "ddp_decoder")
                elem = livesrc_decoders_.ddpdec;
        } break;
        case MAT: {
            g_object_get(G_OBJECT(livesrc_decoders_.matdec), "name", &st, NULL);
            if (std::string(st) == "mat_decoder")
                elem = livesrc_decoders_.matdec;
        } break;
        case THD: {
            g_object_get(G_OBJECT(livesrc_decoders_.thdec), "name", &st, NULL);
            if (std::string(st) == "truehd_decoder")
                elem = livesrc_decoders_.thdec;
        } break;
        case DTSX: {
            g_object_get(G_OBJECT(livesrc_decoders_.dtsxdec), "name", &st, NULL);
            if (std::string(st) == "dtsx_decoder")
                elem = livesrc_decoders_.dtsxdec;
        } break;
        case DTSX_PRO: {
            g_object_get(G_OBJECT(livesrc_decoders_.dtsxdec), "name", &st, NULL);
            if (std::string(st) == "dtsxpro_decoder")
                elem = livesrc_decoders_.dtsxdec;
        } break;
#endif
        case PCM: {
            g_object_get(G_OBJECT(livesrc_parsers_.pcm_stream_detect), "name", &st, NULL);
            if (std::string(st) == "pcmdetector")
                elem = livesrc_parsers_.pcm_stream_detect;
        } break;
        case DSD: {
            g_object_get(G_OBJECT(livesrc_decoders_.avdec_dsd), "name", &st, NULL);
            if (std::string(st) == "avdec_dsd")
                elem = livesrc_decoders_.avdec_dsd;
        } break;
        case IDEC:
            break;
        default:
            g_printerr(
                "Requested decoder is : %d, it is not there in the list of"
                "valid decoders\n",
                decoder);
    }
    g_free(st);
    return elem;
}

int MediaPlayerPrivate::HandleDecoderSetProp(decoder_t decoder,
    std::string prop_name, void *value, Types type) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    GstElement *elem = IsDecoderAvailable(decoder);
    int r = -1;

    if ((decoder != IDEC) && (!elem)) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s Requested decoder : %d, is not available",
            app_name_.c_str(), __func__, decoder);
        return r;
    }

    DTable d_table = GetDecPropMatchTable(decoder);

    r = 0;
    if (d_table.find(prop_name) != d_table.end()) {
        auto val = d_table[prop_name];
        if (std::get<3>(val) != nullptr) {
            std::get<3>(val)(value, &r);
        } else {
            SetElemProperty(elem, prop_name, type, value);
        }

    } else {
        SetElemProperty(elem, prop_name, type, value);
    }
    return r;
}

int MediaPlayerPrivate::HandleDecoderGetProp(decoder_t decoder,
    std::string prop_name, void *value, Types type) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    GstElement *elem = IsDecoderAvailable(decoder);
    int r = -1;

    if ((decoder != IDEC) && (!elem)) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s Requested decoder : %d, is not available",
            app_name_.c_str(), __func__, decoder);
        return r;
    }

    DTable d_table = GetDecPropMatchTable(decoder);

    r = 0;
    if (d_table.find(prop_name) != d_table.end()) {
        auto val = d_table[prop_name];
        if (std::get<2>(val) != nullptr) {
            std::get<2>(val)(value, &r);
        } else {
            GetElemProperty(elem, prop_name, type, value);
        }
    } else {
        GetElemProperty(elem, prop_name, type, value);
    }
    return r;
}

void MediaPlayerPrivate::SetElemProperty(GstElement *elem, std::string prop_name,
    Types type, void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    switch (type) {
        case Types::kInt32: {
            gint32 value_gint32 = *(static_cast<int32_t *>(value));
            g_object_set(G_OBJECT(elem), prop_name.c_str(), value_gint32, NULL);
        } break;
        case Types::kUint32: {
            guint32 value_guint32 = *(static_cast<uint32_t *>(value));
            g_object_set(G_OBJECT(elem), prop_name.c_str(), value_guint32, NULL);
        } break;
        case Types::kBool: {
            gboolean value_gboolean = *(static_cast<bool *>(value));
            g_object_set(G_OBJECT(elem), prop_name.c_str(), value_gboolean, NULL);
        } break;
        case Types::kDouble: {
            gdouble value_gdouble = *(static_cast<double *>(value));
            g_object_set(G_OBJECT(elem), prop_name.c_str(), value_gdouble, NULL);
        } break;
        case Types::kStr: {
            gchar *st = *(static_cast<char **>(value));
            g_object_set(G_OBJECT(elem), prop_name.c_str(), st, NULL);
            g_free(st);
        } break;
        default:
            ADK_LOG_ERROR("%s, " LOGTAG " %s property of type - %d are not currently handled",
                app_name_.c_str(), __func__);
            break;
    }
}

void MediaPlayerPrivate::GetElemProperty(GstElement *elem, std::string prop_name,
    Types type, void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s : property - %s", app_name_.c_str(), __func__, prop_name.c_str());
    switch (type) {
        case Types::kInt32: {
            gint32 value_gint32;
            g_object_get(G_OBJECT(elem), prop_name.c_str(), &value_gint32, NULL);
            *(static_cast<int32_t *>(value)) = value_gint32;
        } break;
        case Types::kUint32: {
            guint32 value_guint32;
            g_object_get(G_OBJECT(elem), prop_name.c_str(), &value_guint32, NULL);
            *(static_cast<uint32_t *>(value)) = value_guint32;
        } break;
        case Types::kBool: {
            gboolean value_gboolean;
            g_object_get(G_OBJECT(elem), prop_name.c_str(), &value_gboolean, NULL);
            *(static_cast<bool *>(value)) = value_gboolean;
        } break;
        case Types::kDouble: {
            gdouble value_gdouble;
            g_object_get(G_OBJECT(elem), prop_name.c_str(), &value_gdouble, NULL);
            *(static_cast<double *>(value)) = value_gdouble;
        } break;
        case Types::kStr: {
            gchar *st;
            g_object_get(G_OBJECT(elem), prop_name.c_str(), &st, NULL);
            if (st) {
                std::string s(st);
                *static_cast<std::string *>(value) = s;
            }
            g_free(st);
        } break;
        default:
            ADK_LOG_ERROR("%s, " LOGTAG " %s property of type - %d are not currently handled",
                app_name_.c_str(), __func__);
            break;
    }
}


void MediaPlayerPrivate::DecoderStaticPropUpdate(decoder_t decoder, std::string prop_name,
    Types type, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, decoder : %d, property : %s",
        app_name_.c_str(), __func__, decoder, prop_name.c_str());
    GstElement *elem = IsDecoderAvailable(decoder);

    if (!elem) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s Requested decoder : %d, is not available",
            app_name_.c_str(), __func__, decoder);
        *r = -1;
        return;
    }

    /*
    If element is in NULL state, set the property to element and no need to relaunch pipeline
    If element is not in NULL state, it would be in the pipeline and need to relaunch pipeline
          DeviceRemoved ->set the property to element -> SetSource
    */
    GstState elem_curState;
    GstState elem_pending;
    auto elem_stateChangeRet = gst_element_get_state(GST_ELEMENT(elem), &elem_curState,
        &elem_pending, GST_CLOCK_TIME_NONE);
    ADK_LOG_INFO(LOGTAG " %s, gst_element_get_state of element returned %d, current state : %s,"
        " pending : %s\n", __func__, elem_stateChangeRet, gst_element_state_get_name(elem_curState),
        gst_element_state_get_name(elem_pending));
    if (elem_curState == GST_STATE_NULL) {
        ADK_LOG_INFO(LOGTAG " %s, requested decoder is in NULL state", __func__);
        SetElemProperty(elem, prop_name, type, value);
        return;
    }

    GstState curState;
    GstState pending;
    auto stateChangeRet = gst_element_get_state(GST_ELEMENT(pipeline_), &curState,
        &pending, GST_CLOCK_TIME_NONE);
    ADK_LOG_INFO(LOGTAG " %s, gst_element_get_state of pipeline returned %d, current state : %s,"
        " pending : %s\n",__func__, stateChangeRet, gst_element_state_get_name(curState),
        gst_element_state_get_name(pending));
    // Only stop if currently not stopped.
    if (curState != GST_STATE_NULL) {
        is_relaunch_ = true;
        DeviceRemoved();
        ADK_LOG_DEBUG(LOGTAG " %s, Device removal is done \n", __func__);
    }

    SetElemProperty(elem, prop_name, type, value);

    if (curState != GST_STATE_NULL) {
        if (!SetSource(player_info_)) {
            ADK_LOG_ERROR(LOGTAG " %s, Unable to restart pipeline\n", __func__);
        } else {
            ADK_LOG_DEBUG(LOGTAG " %s, Able to restart pipeline\n", __func__);
        }
    }
    return;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::PostProcessingStaticPropUpdate(std::string elem_name, std::string prop_name,
    Types type, void *value) {
    ADK_LOG_INFO("%s, " LOGTAG " %s for : %s, property : %s",
        app_name_.c_str(), __func__, elem_name.c_str(), prop_name.c_str());
    GstElement *elem = IsPPElementPresent(elem_name);

    if (!elem) {
        ADK_LOG_ERROR("%s, " LOGTAG " %s, %s element is null",
            app_name_.c_str(), __func__, elem_name.c_str());
        return;
    }

    /*
    If element is in NULL state, set the property to element and no need to relaunch pipeline
    If element is not in NULL state, it would be in the pipeline and need to relaunch pipeline
          DeviceRemoved ->set the property to element -> SetSource
    */
    GstState elem_curState;
    GstState elem_pending;
    auto elem_stateChangeRet = gst_element_get_state(GST_ELEMENT(elem), &elem_curState,
        &elem_pending, GST_CLOCK_TIME_NONE);
    ADK_LOG_INFO(LOGTAG " %s, gst_element_get_state of element returned %d, current state : %s,"
        " pending : %s\n", __func__, elem_stateChangeRet, gst_element_state_get_name(elem_curState),
        gst_element_state_get_name(elem_pending));
    if (elem_curState == GST_STATE_NULL) {
        ADK_LOG_INFO(LOGTAG " %s, requested decoder is in NULL state", __func__);
        SetElemProperty(elem, prop_name, type, value);
        return;
    }

    GstState curState;
    GstState pending;
    auto stateChangeRet = gst_element_get_state(GST_ELEMENT(pipeline_), &curState,
        &pending, GST_CLOCK_TIME_NONE);
    ADK_LOG_INFO(LOGTAG " %s, gst_element_get_state of pipeline returned %d, current state : %s,"
        " pending : %s\n",__func__, stateChangeRet, gst_element_state_get_name(curState),
        gst_element_state_get_name(pending));
    // Only stop if currently not stopped.
    if (curState != GST_STATE_NULL) {
        is_relaunch_ = true;
        DeviceRemoved();
        ADK_LOG_DEBUG(LOGTAG " %s, Device removal is done \n", __func__);
    }

    SetElemProperty(elem, prop_name, type, value);

    if (curState != GST_STATE_NULL) {
        if (!SetSource(player_info_)) {
            ADK_LOG_ERROR(LOGTAG " %s, Unable to restart pipeline\n", __func__);
        } else {
            ADK_LOG_DEBUG(LOGTAG " %s, Able to restart pipeline\n", __func__);
        }
    }
    return;
}


void MediaPlayerPrivate::GetIDECDolbyGraph(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    if (dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP){
        (*(static_cast<int32_t *>(value))) = 1;
        ADK_LOG_DEBUG(LOGTAG " %s:%d Current Dolby graph is dolby decoder + DAP\n",
            __func__, __LINE__);
    } else if(dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_ONLY){
        (*(static_cast<int32_t *>(value))) = 2;
        ADK_LOG_DEBUG(LOGTAG " %s:%d Current Dolby graph is dolby decoder only\n",
            __func__, __LINE__);
    } else {
        (*(static_cast<int32_t *>(value))) = 0;
         ADK_LOG_DEBUG(LOGTAG " %s:%d Current Dolby graph is Complete graph\n",
            __func__, __LINE__);
    }
    return;
}

void MediaPlayerPrivate::SetIDECDolbyGraph(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    if((*(static_cast<int32_t *>(value))) <  0 || (*(static_cast<int32_t *>(value)) > 2)){
        ADK_LOG_ERROR(LOGTAG " Entered value is invalid option for graph selection\n");
        ADK_LOG_DEBUG(LOGTAG " Valid options are:\n For dolby complete graph:- 0\n "
            "For dolby decoder + DAP:- 1\n For dolby decoder only:- 2");
        *r = -1;
        return ;
    }
    if((*(static_cast<int32_t *>(value)))  == 1){
        ADK_LOG_DEBUG(LOGTAG " %s:%d Dolby graph selected is dolby decoder + DAP\n", __func__, __LINE__);
        is_decoder_dap_enabled_ = true;
        decode_only_ = false;
        dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_DAP;
        ADK_LOG_DEBUG(LOGTAG " Relaunching the pipeline now for dolby decoder + DAP to come into effect\n");
        if(!RelaunchPipeline())
            ADK_LOG_ERROR(LOGTAG " %s:%d Unable to relaunch pipeline\n", __func__, __LINE__);
        else
            ADK_LOG_ERROR(LOGTAG " %s:%d Able to relaunch pipeline\n", __func__, __LINE__);
    } else if(((*(static_cast<int32_t *>(value))))  == 2){
        ADK_LOG_DEBUG(LOGTAG " %s:%d Dolby graph selected is dolby decoder only\n", __func__, __LINE__);
        dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_ONLY;
        is_decoder_dap_enabled_ = false;
        decode_only_ = true;
        ADK_LOG_DEBUG(LOGTAG " Relaunching the pipeline now for dolby decoding only to come into effect\n");
        if(!RelaunchPipeline())
            ADK_LOG_ERROR(LOGTAG " %s:%d Unable to relaunch pipeline\n", __func__, __LINE__);
        else
            ADK_LOG_ERROR(LOGTAG " %s:%d Able to relaunch pipeline\n", __func__, __LINE__);
    } else {
        is_decoder_dap_enabled_ = false;
        decode_only_ = false;
        ADK_LOG_DEBUG(LOGTAG " %s:%d Dolby graph selected is complete graph,"
            " regular or extended graph will be selected based of speaker mask\n",
         __func__, __LINE__);
        ADK_LOG_DEBUG(LOGTAG " Relaunching the pipeline now for dolby complete graph to come into effect\n");
        if(!RelaunchPipeline())
            ADK_LOG_ERROR(LOGTAG " %s:%d Unable to relaunch pipeline\n", __func__, __LINE__);
        else
            ADK_LOG_ERROR(LOGTAG " %s:%d Able to relaunch pipeline\n", __func__, __LINE__);
    }
}
#endif

void MediaPlayerPrivate::GetIDECSamplingRate(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s is currently supported for only DSD",
        app_name_.c_str(), __func__);
    if (cur_stream_type_ == GST_STREAM_TYPE_DSD) {
        *(static_cast<uint32_t *>(value)) = dsd_props_.sample_rate;
    } else {
        ADK_LOG_ERROR("%s, " LOGTAG " %s current stream is not DSD", app_name_.c_str(), __func__);
        *r = -1;
    }
    return;
}

void MediaPlayerPrivate::GetIDECChConfig(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s is currently supported for only DSD",
        app_name_.c_str(), __func__);
    if (cur_stream_type_ == GST_STREAM_TYPE_DSD) {
        *(static_cast<int32_t *>(value)) = dsd_props_.channels;
    } else {
        ADK_LOG_ERROR("%s, " LOGTAG " %s current stream is not DSD", app_name_.c_str(), __func__);
        *r = -1;
    }
    return;
}

void MediaPlayerPrivate::GetIDECDsdType(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s is currently supported for only DSD",
        app_name_.c_str(), __func__);
    if (cur_stream_type_ == GST_STREAM_TYPE_DSD) {
        *(static_cast<uint32_t *>(value)) = dsd_props_.dsd_type;
    } else {
        ADK_LOG_ERROR("%s, " LOGTAG " %s current stream is not DSD", app_name_.c_str(), __func__);
        *r = -1;
    }
    return;
}

void MediaPlayerPrivate::GetIDECDecSamplFreq(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    const char *prop_str = "sample-rate";

    //handling in case of DSD
    if (cur_stream_type_ == GST_STREAM_TYPE_DSD) {
        if (dsd_path_ == DSD_PATH_NON_NATIVE) {
            *(static_cast<uint32_t *>(value)) = ((dsd_props_.sample_rate) * (dsd_props_.dsd_type)) / 8;
            ADK_LOG_INFO("%s, " LOGTAG "property DecSamplFreq value in DSD is : %d\n",
                app_name_.c_str(), *(static_cast<uint32_t *>(value)));
        } else {
            *r = -1;
            ADK_LOG_ERROR("%s, " LOGTAG "DSD path is Native\n", app_name_.c_str());
        }
        return;
    }

    //check if the current stream is encoded,
    if (cur_stream_type_ == GST_STREAM_TYPE_ENCODED

        || cur_stream_type_ == GST_STREAM_TYPE_DTS_CD) {
        guint value_guint;
        //check what is the active decoder(current codec type) in the pipeline
        //generally "sample-rate" of the decoder is returned
        if ((cur_codec_type_ == GST_CODEC_TYPE_DDP) || (cur_codec_type_ == GST_CODEC_TYPE_DD)) {
            g_object_get(G_OBJECT(livesrc_decoders_.ddpdec), prop_str, &value_guint, NULL);
            ADK_LOG_INFO("%s, " LOGTAG "property DecSamplFreq value in DD/DDP decoder is : ",
                app_name_.c_str());
        } else if ((cur_codec_type_ == GST_CODEC_TYPE_MAT)
            || (cur_codec_type_ == GST_CODEC_TYPE_THD)) {
            int32_t mat_val = 0, thd_val = 0;
            g_object_get(G_OBJECT(livesrc_decoders_.thdec), "stream-type", &thd_val, NULL);
            g_object_get(G_OBJECT(livesrc_decoders_.matdec), "stream-type", &mat_val, NULL);
            if ((mat_val == 2) || (mat_val == 3)) {
                g_object_get(G_OBJECT(livesrc_decoders_.matdec), prop_str, &value_guint, NULL);
                ADK_LOG_INFO("%s, " LOGTAG "property DecSamplFreq value in MAT decoder is : ",
                    app_name_.c_str());
            } else if (mat_val == 1) {
                if ((thd_val == 0) || (thd_val == 1)) {
                    g_object_get(G_OBJECT(livesrc_decoders_.thdec), prop_str, &value_guint, NULL);
                    ADK_LOG_INFO("%s, " LOGTAG "property DecSamplFreq value in THD decoder is : ",
                        app_name_.c_str());
                }
            }
        } else if (cur_codec_type_ == GST_CODEC_TYPE_DTSX
            || cur_codec_type_ == GST_CODEC_TYPE_DTS_CD) {
            g_object_get(G_OBJECT(livesrc_decoders_.dtsxdec), "sampling-rate", &value_guint, NULL);
            ADK_LOG_INFO("%s, " LOGTAG "property DecSamplFreq value in DTSX decoder is : ",
                app_name_.c_str());
        } else if (cur_codec_type_ == GST_CODEC_TYPE_AAC || cur_codec_type_ == GST_CODEC_TYPE_MP3
            || cur_codec_type_ == GST_CODEC_TYPE_WMA || cur_codec_type_ == GST_CODEC_TYPE_ALS) {
            *(static_cast<uint32_t *>(value)) = static_cast<uint32_t>(params_.sampling_rate);
            return;
        }
        *(static_cast<uint32_t *>(value)) = value_guint;
        ADK_LOG_INFO("%s, " LOGTAG " %d\n", app_name_.c_str(), *(static_cast<uint32_t *>(value)));
    } else {
        *r = -1;
        ADK_LOG_ERROR("%s, " LOGTAG " No Active Decoder", app_name_.c_str());
    }
}

void MediaPlayerPrivate::GetIDECOutputSamplingFrequency(void* value, int* r) {
    ADK_LOG_INFO("%s Enter\n", __func__);
    uint32_t sample_freq = 0;
    if (NULL != pulsedirectsink_) {
        /* check if pulsedirect sink is in running state or not */
        GstState current_state = GST_STATE_NULL;
        gst_element_get_state(
                GST_ELEMENT(pulsedirectsink_), &current_state, NULL, GST_CLOCK_TIME_NONE);
        if (GST_STATE_PLAYING == current_state) {
            GstPad *sink_pad = gst_element_get_static_pad(pulsedirectsink_, "sink");
            GstCaps *sink_caps = gst_pad_get_current_caps(sink_pad);
            const GValue *val = gst_structure_get_value(
                    gst_caps_get_structure(sink_caps, 0), "rate");
            if (G_VALUE_HOLDS_INT(val)) {
                sample_freq = g_value_get_int(val);
            } else {
                ADK_LOG_WARNING(" %s pulsedirect sink rate found as non-int\n", __func__);
            }
            gst_object_unref(GST_OBJECT(sink_pad));
            gst_caps_unref(sink_caps);
        } else {
            ADK_LOG_WARNING(" %s pulsedirect sink found in non-playing state %d\n",
                __func__, current_state);
        }
    } else{
        ADK_LOG_WARNING(" %s pulsedirect sink not found\n", __func__);
    }

    *(static_cast<uint32_t *>(value)) = sample_freq;
    ADK_LOG_INFO("%s Exit %d\n", __func__, sample_freq);
}

void MediaPlayerPrivate::GetIDECDecChConfig(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    const char *prop_str = "channel-config";

    //handling in case of DSD
    if (cur_stream_type_ == GST_STREAM_TYPE_DSD) {
        if (dsd_path_ == DSD_PATH_NON_NATIVE) {
            *(static_cast<int32_t *>(value)) = dsd_props_.channels;
            ADK_LOG_INFO("%s, " LOGTAG
                         "Note : in case of DSD, property DecChConfig gives"
                         " the number of channels\n",
                app_name_.c_str());
            ADK_LOG_INFO("%s, " LOGTAG "property DecChConfig value in DSD is : %d\n",
                app_name_.c_str(), *(static_cast<int32_t *>(value)));
        } else {
            *r = -1;
            ADK_LOG_ERROR("%s, " LOGTAG "DSD path is Native\n", app_name_.c_str());
        }
        return;
    }

    //check if the current stream is encoded,
    if (cur_stream_type_ == GST_STREAM_TYPE_ENCODED
        || cur_stream_type_ == GST_STREAM_TYPE_DTS_CD) {
        gint value_gint;
        ADK_LOG_INFO("%s, " LOGTAG "property DecChConfig value in ", app_name_.c_str());
        //check what is the active decoder(current codec type) in the pipeline
        //generally "channel-config" of the decoder is returned.
        if ((cur_codec_type_ == GST_CODEC_TYPE_DDP) || (cur_codec_type_ == GST_CODEC_TYPE_DD)) {
            g_object_get(G_OBJECT(livesrc_decoders_.ddpdec), prop_str, &value_gint, NULL);
            ADK_LOG_INFO("%s, " LOGTAG "DD/DDP decoder is : ", app_name_.c_str());
        } else if ((cur_codec_type_ == GST_CODEC_TYPE_MAT)
            || (cur_codec_type_ == GST_CODEC_TYPE_THD)) {
            int32_t mat_val = 0, thd_val = 0;
            g_object_get(G_OBJECT(livesrc_decoders_.thdec), "stream-type", &thd_val, NULL);
            g_object_get(G_OBJECT(livesrc_decoders_.matdec), "stream-type", &mat_val, NULL);
            if ((mat_val == 2) || (mat_val == 3)) {
                g_object_get(G_OBJECT(livesrc_decoders_.matdec), prop_str, &value_gint, NULL);
                ADK_LOG_INFO("%s, " LOGTAG "MAT decoder is : ", app_name_.c_str());
            } else if (mat_val == 1) {
                if ((thd_val == 0) || (thd_val == 1)) {
                    g_object_get(G_OBJECT(livesrc_decoders_.thdec), prop_str, &value_gint, NULL);
                    ADK_LOG_INFO("%s, " LOGTAG "THD decoder is : ", app_name_.c_str());
                }
            }
        } else if (cur_codec_type_ == GST_CODEC_TYPE_DTSX
            || cur_codec_type_ == GST_CODEC_TYPE_DTS_CD) {
            g_object_get(G_OBJECT(livesrc_decoders_.dtsxdec), "spkrout", &value_gint, NULL);
            ADK_LOG_INFO("%s, " LOGTAG "DTSX decoder is : ", app_name_.c_str());
        } else if (cur_codec_type_ == GST_CODEC_TYPE_AAC || cur_codec_type_ == GST_CODEC_TYPE_MP3
            || cur_codec_type_ == GST_CODEC_TYPE_WMA || cur_codec_type_ == GST_CODEC_TYPE_ALS) {
            *(static_cast<int32_t *>(value)) = static_cast<int32_t>(params_.channels);
            return;
        }
        *(static_cast<int32_t *>(value)) = value_gint;
        ADK_LOG_INFO("%s, " LOGTAG "%d\n", app_name_.c_str(), *(static_cast<int32_t *>(value)));
    } else {
        *r = -1;
        ADK_LOG_ERROR("%s, " LOGTAG " No Active Decoder\n", app_name_.c_str());
    }
}

void MediaPlayerPrivate::SetIDECDecChConfig(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    const char *prop_str = "channel-config";

    //handling in case of DSD
    if (cur_stream_type_ == GST_STREAM_TYPE_DSD) {
        *r = -1;
        ADK_LOG_ERROR("%s, " LOGTAG
                      "setting of DecChConfig is not supported for DSD"
                      " type streams\n",
            app_name_.c_str());
        return;
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    //check if the current stream is encoded,
    if (cur_stream_type_ == GST_STREAM_TYPE_ENCODED
        || cur_stream_type_ == GST_STREAM_TYPE_DTS_CD) {
        ADK_LOG_INFO("%s, " LOGTAG " property is DecChConfig, value is %d, is set on ",
            app_name_.c_str(), *(static_cast<int32_t *>(value)));
        //check what is the active decoder(current codec type) in the pipeline
        //this operation is supported for only DDP,MAT,THD,DTSX(and the element property name
        //is "channel-config", and "spkrout" in case of DTSX), if any other decoder is present,
        //operarion is not permitted
        if ((cur_codec_type_ == GST_CODEC_TYPE_DDP) || (cur_codec_type_ == GST_CODEC_TYPE_DD)) {
            g_object_set(G_OBJECT(livesrc_decoders_.ddpdec), prop_str, *(static_cast<int32_t *>(value)), NULL);
            ADK_LOG_INFO("%s, " LOGTAG "DD/DDP decoder\n", app_name_.c_str());
        } else if ((cur_codec_type_ == GST_CODEC_TYPE_MAT)
            || (cur_codec_type_ == GST_CODEC_TYPE_THD)) {
            int32_t mat_val = 0, thd_val = 0;
            g_object_get(G_OBJECT(livesrc_decoders_.thdec), "stream-type", &thd_val, NULL);
            g_object_get(G_OBJECT(livesrc_decoders_.matdec), "stream-type", &mat_val, NULL);
            if ((mat_val == 2) || (mat_val == 3)) {
                g_object_set(G_OBJECT(livesrc_decoders_.matdec), prop_str, *(static_cast<int32_t *>(value)), NULL);
                ADK_LOG_INFO("%s, " LOGTAG "MAT decoder\n", app_name_.c_str());
            } else if (mat_val == 1) {
                if ((thd_val == 0) || (thd_val == 1)) {
                    g_object_set(G_OBJECT(livesrc_decoders_.thdec), prop_str, *(static_cast<int32_t *>(value)), NULL);
                    ADK_LOG_INFO("%s, " LOGTAG "THD decoder\n", app_name_.c_str());
                }
            }
        } else if (cur_codec_type_ == GST_CODEC_TYPE_DTSX
            || cur_codec_type_ == GST_CODEC_TYPE_DTS_CD) {
            ADK_LOG_INFO("%s, " LOGTAG "DTSX decoder\n", app_name_.c_str());
            DecoderStaticPropUpdate(decoder_t::DTSX, "spkrout", Types::kInt32, value, r);
        } else {
            *r = -1;
            ADK_LOG_ERROR("%s, " LOGTAG
                          " current decoder does not support setting of"
                          " DecChConfig\n",
                app_name_.c_str());
            return;
        }
    } else {
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG "No Active Decoder\n", app_name_.c_str());
    }
#endif
}

static const char *stream_type_to_string(gst_stream_type_t stream_type, gst_codec_type_t codec_type) {
    switch (stream_type) {
        case GST_STREAM_TYPE_ENCODED:
            switch (codec_type) {
#ifdef MELOD_DOLBY_PP_PLUGINS
                case GST_CODEC_TYPE_DD:
                    return "DD";
                case GST_CODEC_TYPE_DDP:
                    return "DDP";
                case GST_CODEC_TYPE_MAT:
                    return "MAT";
                case GST_CODEC_TYPE_THD:
                    return "TrueHD";
                case GST_CODEC_TYPE_DTSX:
                    return "DTS";
#endif
                case GST_CODEC_TYPE_MP3:
                    return "MP3";
                case GST_CODEC_TYPE_AAC:
                    return "AAC";
                case GST_CODEC_TYPE_WMA:
                    return "WMA";
                case GST_CODEC_TYPE_ALS:
                    return "ALS";
                default:
                    return "ENCODED";
            }
        case GST_STREAM_TYPE_PCM:
            return "PCM";
        case GST_STREAM_TYPE_PCM_ZERO:
            return "PCM Zero";
#ifdef MELOD_DOLBY_PP_PLUGINS
        case GST_STREAM_TYPE_DTS_CD:
            return "DTS CD";
#endif
        case GST_STREAM_TYPE_DSD:
            return "DSD";
        case GST_STREAM_TYPE_ERROR:
            return "Unknown";
        default:
            return "INVALID";
    }
}

static int get_string_format_from_stream_type(const char * stream_type) {
#ifdef MELOD_DOLBY_PP_PLUGINS
   if ( !g_strcmp0(stream_type,"MAT ATMOS"))
       return STREAM_FORMAT_MAT_ATMOS;
   else if ( !g_strcmp0(stream_type,"MAT CH"))
       return STREAM_FORMAT_MAT_CH;
   else if ( !g_strcmp0(stream_type,"THD CH"))
       return STREAM_FORMAT_THD_CH;
   else if ( !g_strcmp0(stream_type,"THD ATMOS"))
       return STREAM_FORMAT_THD_ATMOS;
   else if ( !g_strcmp0(stream_type,"DDP ATMOS"))
       return STREAM_FORMAT_DDP_ATMOS;
   else if ( !g_strcmp0(stream_type,"DDP CH"))
       return STREAM_FORMAT_DDP_CH;
   else if ( !g_strcmp0(stream_type,"DD ATMOS"))
       return STREAM_FORMAT_DD_ATMOS;
   else if ( !g_strcmp0(stream_type,"DD CH"))
       return STREAM_FORMAT_DD_CH;
   else if ( !g_strcmp0(stream_type,"DTSX"))
       return STREAM_FORMAT_DTSX;
   else if ( !g_strcmp0(stream_type,"DTS CD"))
       return STREAM_FORMAT_DTS_CD;
   else if ( !g_strcmp0(stream_type,"DSD"))
       return STREAM_FORMAT_DSD;
    else
#endif
   if ( !g_strcmp0(stream_type,"PCM"))
       return STREAM_FORMAT_PCM;
    else if ( !g_strcmp0(stream_type,"PCM Zero"))
       return STREAM_FORMAT_PCM_ZERO;
    else if ( !g_strcmp0(stream_type,"AAC"))
       return STREAM_FORMAT_AAC;
    else if ( !g_strcmp0(stream_type,"WMA"))
       return STREAM_FORMAT_WMA;
    else if ( !g_strcmp0(stream_type,"MP3"))
       return STREAM_FORMAT_MP3;
    else if ( !g_strcmp0(stream_type,"ALS"))
       return STREAM_FORMAT_ALS;
   else
       return STREAM_FORMAT_UNKNOWN;
}

void MediaPlayerPrivate::stream_type_changed(gst_stream_type_t new_stream_type,
    gst_codec_type_t codec_type)
{
    const char *stream_type_string = NULL;
    gst_stream_type_t stream_type;

    stream_type_string = stream_type_to_string(new_stream_type, codec_type);
    ADK_LOG_INFO("%s Enter stream_type %d codec_type %d stream type string %s "
        "current_stream_format_ %d\n", __func__, new_stream_type, codec_type,
        stream_type_string, current_stream_format_);

    if (new_stream_type == GST_STREAM_TYPE_ENCODED) {
#ifdef MELOD_DOLBY_PP_PLUGINS
        if ((codec_type == GST_CODEC_TYPE_MAT) || (codec_type == GST_CODEC_TYPE_THD)) {
            int32_t mat_val = 0;
            int32_t thd_val = 0;
            g_object_get(G_OBJECT(livesrc_decoders_.thdec), "stream-type", &thd_val, NULL);
            g_object_get(G_OBJECT(livesrc_decoders_.matdec), "stream-type", &mat_val, NULL);

            if (mat_val == 2) {
                stream_type_string = "MAT ATMOS";
            } else if (mat_val == 3) {
                stream_type_string = "MAT CH";
            } else if (mat_val == 1) {
                if (thd_val == 0)
                    stream_type_string = "THD CH";
                else if (thd_val == 1)
                    stream_type_string = "THD ATMOS";
            }
        } else if ((codec_type == GST_CODEC_TYPE_DD) || (codec_type == GST_CODEC_TYPE_DDP)) {
            int32_t obj_val = 0;
            int32_t media_type = 0;
            g_object_get(G_OBJECT(livesrc_decoders_.ddpdec), "object-audio", &obj_val, NULL);
            g_object_get(G_OBJECT(livesrc_decoders_.ddpdec), "media-type", &media_type, NULL);

            if (media_type == 3) {
                if (obj_val == 1)
                    stream_type_string = "DD ATMOS";
                else if (obj_val == 0)
                    stream_type_string = "DD CH";
            } else if ( media_type == 4) {
                if (obj_val == 1)
                    stream_type_string = "DDP ATMOS";
                else if (obj_val == 0)
                    stream_type_string = "DDP CH";
            }
        } else if ( codec_type == GST_CODEC_TYPE_DTSX )
             stream_type_string = "DTSX";
#endif
    } else if (new_stream_type == GST_STREAM_TYPE_PCM) {
        if (cur_stream_type_ == GST_STREAM_TYPE_DTS_CD)
            stream_type_string = "DTS CD";
    }

    current_stream_format_ = get_string_format_from_stream_type(stream_type_string);
    //trigger DetectedFormat Signal
    SendMessageSignal(MediaPlayer::MessageSignal::DETECTED_FORMAT, FALSE,
        get_current_stream_format());
    ADK_LOG_INFO("%s Exit stream_type %d codec_type %d stream type string %s "
        "current_stream_format_ %d\n", __func__, new_stream_type, codec_type,
        stream_type_string, current_stream_format_);
}

std::string MediaPlayerPrivate::get_current_stream_format( ) {
   switch ( current_stream_format_ )
    {
#ifdef MELOD_DOLBY_PP_PLUGINS
      case STREAM_FORMAT_DD_CH :
             return "DD CH";
      case STREAM_FORMAT_DD_ATMOS:
             return "DD ATMOS";
      case STREAM_FORMAT_DDP_CH:
             return "DDP CH";
      case STREAM_FORMAT_DDP_ATMOS:
             return "DDP ATMOS";
      case STREAM_FORMAT_MAT_CH:
             return "MAT CH";
      case STREAM_FORMAT_MAT_ATMOS:
             return "MAT ATMOS";
      case STREAM_FORMAT_THD_CH:
             return "THD CH";
      case STREAM_FORMAT_THD_ATMOS:
             return "THD ATMOS";
      case STREAM_FORMAT_DTSX:
             return "DTSX";
      case STREAM_FORMAT_DTS_CD:
             return "DTS CD";
      case STREAM_FORMAT_DSD:
             return "DSD";
#endif
      case STREAM_FORMAT_PCM:
             return "PCM";
      case STREAM_FORMAT_PCM_ZERO:
             return "PCM Zero";
      case STREAM_FORMAT_AAC:
             return "AAC";
      case STREAM_FORMAT_WMA:
             return "WMA";
      case STREAM_FORMAT_MP3:
             return "MP3";
      case STREAM_FORMAT_ALS:
             return "ALS";
      case STREAM_FORMAT_UNKNOWN:
      default:
             return "UNKNOWN";
    }
}

void MediaPlayerPrivate::GetDetectedFormat(void *value, int *r) {
    std::string detected_format = get_current_stream_format();
    ADK_LOG_INFO("%s, " LOGTAG " %s detected format is : %s", app_name_.c_str(),
        __func__, detected_format.c_str());
    *static_cast<std::string *>(value) = detected_format;
}

void MediaPlayerPrivate::GetPipelineGraphEnable(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        pipeline_graph_enable_);
    *(static_cast<bool *>(value)) = pipeline_graph_enable_;
    return;
}

void MediaPlayerPrivate::SetPipelineGraphEnable(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    pipeline_graph_enable_ = *(static_cast<bool *>(value));
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        pipeline_graph_enable_);
    return;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::GetDtsxProblindparma(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        dtsdecprops_.blindparma_);
    *(static_cast<bool *>(value)) = dtsdecprops_.blindparma_;
    return;
}
#endif
void MediaPlayerPrivate::GetIDECEnforcePCM(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        enforce_pcm_);
    *(static_cast<bool *>(value)) = enforce_pcm_;
    return;
}

void MediaPlayerPrivate::SetIDECEnforcePCM(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    enforce_pcm_ = *(static_cast<bool *>(value));
    gboolean value_bool = enforce_pcm_;
    if ((cur_stream_type_ == GST_STREAM_TYPE_ENCODED)
#ifdef MELOD_DOLBY_PP_PLUGINS
        ||(cur_stream_type_ == GST_STREAM_TYPE_DTS_CD)
#endif
        ) {
        if (enforce_pcm_)
            ADK_LOG_INFO("%s, " LOGTAG " %s Set mute on pulsesink", app_name_.c_str(), __func__);
        else
            ADK_LOG_INFO("%s, " LOGTAG " %s Set un-mute on pulsesink", app_name_.c_str(), __func__);

        g_object_set(G_OBJECT(pulsesink_), "mute", value_bool, NULL );
    } else if (!(enforce_pcm_)) {
        ADK_LOG_INFO("%s, " LOGTAG " %s Set un-mute on pulsesink", app_name_.c_str(), __func__);
        g_object_set(G_OBJECT(pulsesink_), "mute", value_bool, NULL );
    }
}

void MediaPlayerPrivate::IDECDSDPath(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    std::string dsdpath = *static_cast<std::string *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s %s", app_name_.c_str(), __func__, dsdpath.c_str());

    if (dsdpath == "Native") {
        chosen_dsd_path_ = DSD_PATH_NATIVE;
        ADK_LOG_INFO("%s, " LOGTAG " %s chosen_dsd_path_ set to %d", app_name_.c_str(), __func__, chosen_dsd_path_);
    } else if (dsdpath == "Non-Native") {
        chosen_dsd_path_ = DSD_PATH_NON_NATIVE;
        ADK_LOG_INFO("%s, " LOGTAG " %s chosen_dsd_path_ set to %d", app_name_.c_str(), __func__, chosen_dsd_path_);
    } else {
        ADK_LOG_ERROR("%s, " LOGTAG " %s valid dsd path is not provided",
            app_name_.c_str(), __func__, dsdpath.c_str());
        *r = -1;
    }
    return;
}


void MediaPlayerPrivate::SetUnknownPCMSampleCount(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    uint32_t value_uint32 = *(static_cast<uint32_t *>(value));
    ADK_LOG_INFO("%s, " LOGTAG " %s value provided is : %d", app_name_.c_str(),
        __func__, value_uint32);
    gint value_int = static_cast<int32_t>(value_uint32);
    g_object_set(G_OBJECT(livesrc_parsers_.stream_detect), "UnknownPCMSampleCount", value_int, NULL);
    g_object_set(G_OBJECT(livesrc_parsers_.pcm_stream_detect), "UnknownPCMSampleCount", value_int, NULL);
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::SetDtsxProblindparma(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    dtsdecprops_.blindparma_ = *(static_cast<bool *>(value));
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        dtsdecprops_.blindparma_);
    GstElement *elem = IsDecoderAvailable(decoder_t::DTSX_PRO);
    if (elem != NULL) {
        if (dtsdecprops_.blindparma_ == TRUE) {
            g_object_set(G_OBJECT(elem), "enableblindparma", TRUE, NULL);
        } else {
            g_object_set(G_OBJECT(elem), "disableblindparma", TRUE, NULL);
        }
    } else {
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG "%s DTSX Pro Decoder is not present\n",
            app_name_.c_str(), __func__);
    }
    return;
}

void MediaPlayerPrivate::GetDtsxProdirectmode(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        dtsdecprops_.directmode_);
    *(static_cast<bool *>(value)) = dtsdecprops_.directmode_;
    return;
}

void MediaPlayerPrivate::SetDtsxProdirectmode(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    dtsdecprops_.directmode_ = *(static_cast<bool *>(value));
    ADK_LOG_INFO("%s, " LOGTAG " %s, value is : %d", app_name_.c_str(), __func__,
        dtsdecprops_.directmode_);
    GstElement *elem = IsDecoderAvailable(decoder_t::DTSX_PRO);
    if (elem != NULL) {
        if (dtsdecprops_.directmode_ == TRUE) {
            g_object_set(G_OBJECT(elem), "enabledirectmode", TRUE, NULL);
        } else {
            g_object_set(G_OBJECT(elem), "disabledirectmode", TRUE, NULL);
        }
    } else {
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG "%s DTSX Pro Decoder is not present\n",
            app_name_.c_str(), __func__);
    }
    return;
}
#endif

void MediaPlayerPrivate::GetPcmSamplingRate(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    if (cur_stream_type_ == GST_STREAM_TYPE_ENCODED
        || cur_stream_type_ == GST_STREAM_TYPE_DTS_CD) {
        /* Don't call PCM plugin as these are valid only when PCM stream is running */
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG " %s No valid PCM running", app_name_.c_str(), __func__);
        return;
    }

    GstElement *elem = IsDecoderAvailable(decoder_t::PCM);
    if (elem != NULL) {
        gint value_gint;
        g_object_get(G_OBJECT(elem), "SamplingRate", &value_gint, NULL );
        *(static_cast<int32_t *>(value)) = value_gint;
    } else {
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG "%s pcmstreamdetect is not present\n",
            app_name_.c_str(), __func__);
    }

    return;
}

void MediaPlayerPrivate::GetPcmChConfig(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    //check if the curren
    if (cur_stream_type_ == GST_STREAM_TYPE_ENCODED
        || cur_stream_type_ == GST_STREAM_TYPE_DTS_CD) {
        /* Don't call PCM plugin as these are valid only when PCM stream is running */
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG " %s No valid PCM running", app_name_.c_str(), __func__);
        return;
    }

    GstElement *elem = IsDecoderAvailable(decoder_t::PCM);
    if (elem != NULL) {
        gchar *st = NULL;
        g_object_get(G_OBJECT(elem), "ChConfig", &st, NULL );
        if (st) {
            std::string s(st);
            *static_cast<std::string *>(value) = s;
        }
    } else {
        *r = -1;
        ADK_LOG_INFO("%s, " LOGTAG "%s pcmstreamdetect is not present\n",
            app_name_.c_str(), __func__);
    }

    return;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
bool dlb_dap_get_channel_format_ar_mask (uint64_t speakers, dlb_dap_channel_format_t *fmt)
{
    int idx, heights = 0, grounds = 0, lfe = 0;

    if (fmt == NULL ) {
        return false;
    }

    for (idx = 0; idx <= AR_SPEAKER_MASK_MAX_INDEX; ++idx) {
        uint64_t mask = 1 << idx;
        if (speakers & mask & AR_SPEAKER_HEIGHTS_MASK) {
            heights = AR_SPEAKER_IS_SINGLE(mask) ? heights + 1 : heights + 2;
        } else if (speakers & mask & AR_SPEAKER_LFE_MASK) {
            lfe = 1;
        } else if (speakers & mask) {
            grounds = AR_SPEAKER_IS_SINGLE(mask) ? grounds + 1 : grounds + 2;
        }
    }

    fmt->ground_channel_num = grounds;
    fmt->height_channel_num = heights;
    fmt->lfe = lfe;
    fmt->channel_num = grounds + heights + lfe;

    return true;
}

/* check if the speaker-mask provided is valid for regular graph.
   The below mask are provided as per Dolby's specification
 */
int is_valid_regular_graph_spkr_mask( uint64_t spkr_mask)
{

     GST_CAT_DEBUG(GST_CAT_DEFAULT," speaker mask is %lld ",spkr_mask);

     switch(spkr_mask) {
         case AR_SPEAKER_20_MASK: {
             GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 2 channels");
         }
             break;
         case AR_SPEAKER_21_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 2.1 channels");
         }
             break;
         case AR_SPEAKER_201_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 2.0.1 channels");
         }
             break;
         case AR_SPEAKER_211_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 2.1.1 channels");
         }
             break;
         case AR_SPEAKER_202_MASK: {
               GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 2.0.2 channels");
         }
             break;
         case AR_SPEAKER_212_MASK: {
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 2.1.2 channels");
         }
             break;
         case AR_SPEAKER_30_MASK: {
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 3 channels");
         }
             break;
         case AR_SPEAKER_31_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 3.1 channels");

         }
             break;
         case AR_SPEAKER_302_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 3.0.2 channels");

         }
             break;
         case AR_SPEAKER_312_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 3.1.2 channels");

         }
             break;
         case AR_SPEAKER_311_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 3.1.1 channels");

         }
             break;
         case AR_SPEAKER_301_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 3.0.1 channels");

         }
             break;
         case AR_SPEAKER_40_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4 channels");

         }
            break;
         case AR_SPEAKER_402_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.0.2 channels");

         }
             break;
         case AR_SPEAKER_404_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.0.4 channels");

         }
             break;
         case AR_SPEAKER_412_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.1.2 channels");

         }
             break;
         case AR_SPEAKER_414_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.1.4 channels");

         }
             break;
         case AR_SPEAKER_41_MASK:  {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.1 channels");

         }
             break;
         case AR_SPEAKER_411_MASK:  {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.1.1 channels");

         }
             break;
         case AR_SPEAKER_401_MASK:  {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 4.0.1 channels");

         }
             break;
         case AR_SPEAKER_50_MASK:  {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.0 channels");

         }
             break;
         case AR_SPEAKER_502_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.0.2 channels");

         }
             break;
         case AR_SPEAKER_504_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.0.4 channels");

         }
             break;
         case AR_SPEAKER_512_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.1.2 channels");

         }
             break;
         case AR_SPEAKER_514_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.1.4 channels");

         }
             break;
         case AR_SPEAKER_51_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.1 channels");

         }
             break;
         case AR_SPEAKER_511_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.1.1 channels");

         }
             break;
         case AR_SPEAKER_501_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 5.0.1 channels");

         }
             break;
          case AR_SPEAKER_60_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 6.0 channels");

         }
             break;
         case AR_SPEAKER_61_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 6.1 channels");

         }
             break;

         case AR_SPEAKER_612_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 6.1.2 channels");

         }
             break;

          case AR_SPEAKER_602_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 6.0.2 channels");

         }
             break;

         case AR_SPEAKER_614_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 6.1.4 channels");

         }
             break;
         case AR_SPEAKER_604_MASK:  {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 6.0.4 channels");

         }
            break;
         case AR_SPEAKER_70_MASK:  {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 7.0 channels");

         }
            break;
         case AR_SPEAKER_702_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 7.0.2 channels");

         }
            break;
         case AR_SPEAKER_704_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 7.0.4 channels");

         }
            break;
         case AR_SPEAKER_712_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 7.1.2 channels");

         }
            break;
         case AR_SPEAKER_714_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 7.1.4 channels");

         }
            break;
         case AR_SPEAKER_71_MASK: {
              GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP: output-speaker-mask set to 7.1 channels");

         }
           break;
         default: {

             return -1;
         }
             break;
     }
     return 0;

}

/*Set dap speaker mask */
uint64_t set_dap_output_speaker_mask ( gst_dolby_graph_type_t  graph_type , uint64_t spkr_mask )
{
    /* For Regular speaker-mask, check if it is valid
        or set to default 5.1.2 channel mask
       For dec->dap graph, speaker-mask should be regular*/

    if ( GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP == graph_type || GST_GRAPH_TYPE_DOLBY_DEC_DAP == graph_type  )
    {
            GST_CAT_DEBUG(GST_CAT_DEFAULT," Validating speaker-mask for DAP in regular graph ... ");

        if ( -1 == is_valid_regular_graph_spkr_mask(spkr_mask) )
        {
            GST_CAT_DEBUG(GST_CAT_DEFAULT," speaker-mask is invalid for regular graph!, use -h option to get valid speaker-mask for loop-back\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT," DAP: output-speaker-mask set to 5.1.2 channels \n");
            spkr_mask = AR_SPEAKER_512_MASK;
        }

    } else if ( GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR == graph_type )
    {
          /* For Extended speaker-mask:
        1. Remove extended speakers from mask
        2. Remove more than 2 heights if existing */
        GST_CAT_DEBUG(GST_CAT_DEFAULT," extended speakers will be removed for DAP output-speaker-mask");
        if (spkr_mask & AR_SPEAKER_HEIGHTS_MASK)
        {
            spkr_mask &= ~AR_SPEAKER_HEIGHTS_MASK;
            spkr_mask |= AR_SPEAKER_LTM_RTM_MASK;
        }
        spkr_mask &= ~AR_SPEAKER_EXTENDED_MASK;
    }
    return spkr_mask;
}

/**
 * Get DAP height filter mode
 */
int get_dap_height_filter_mode (const uint64_t speakers, const int virtualization_enabled,
                                const int height_filter_enabled)
{
    if (height_filter_enabled) {
        if (speakers & AR_SPEAKER_HEIGHTS_MASK)
            return QAP_DAP_CPDP_HEIGHT_FILTER_UP_FIRING;
        else if (virtualization_enabled)
            return QAP_DAP_CPDP_HEIGHT_FILTER_FRONT_FIRING;
    }

    return QAP_DAP_CPDP_HEIGHT_FILTER_DISABLED;
}

/* Because we are not allowing for setting virtualization angle for speakers
 * that are not present in the layout we want to overwrite default values
 * so we have downmixed channel angles the same as real speakers positions. */

void dap_update_virtualisation_mode( uint64_t spkr_mask, struct dap_dbus_handle *u )
{
    /* Flag indicating surrounds speakers presence in output configuration */
    int surr_speakers_present
            = ( spkr_mask & AR_SPEAKER_LS_RS_MASK);
    /* Flag indicating surrounds speakers presence in output configuration */
    int rear_surr_speakers_present
            = (spkr_mask & AR_SPEAKER_LRS_RRS_MASK);
    /* Flag indicating height speakers presence in output configuration */
    int height_speakers_present
            = (spkr_mask & AR_SPEAKER_HEIGHTS_MASK);
    int rear_height_speakers_present
            = (spkr_mask &
                    (AR_SPEAKER_LTR_RTR_MASK | AR_SPEAKER_LRH_RRH_MASK));

     /* If there is no height speakers and front speakers are virtualized
       set angle of downmixed height channels to front speakers angle. */
    if (!height_speakers_present && u->static_params.front_angle)
         u->static_params.height_angle = u->static_params.front_angle;

    /* For configuration without surround speakers set implicitly surround
       angle to front angle if specified or 30 where we assume LR are in
        correct positions. */

    if ( !surr_speakers_present ) {
          u->static_params.surr_angle =
                        u->static_params.front_angle ?
                        u->static_params.front_angle : 30;
    }
    else if (!height_speakers_present) {
        u->static_params.rear_height_angle =
                rear_surr_speakers_present ?
                        u->static_params.rear_surr_angle :
                        u->static_params.surr_angle;

    }
    else if (rear_surr_speakers_present && !rear_height_speakers_present)    {
        u->static_params.rear_height_angle =
                u->static_params.height_angle;
    }

    /* When the surround virtualizer is enabled and speaker layout is without
     * height speakers. In this case, for proper working of the virtualizer,
     * the height filter mode must be set to DAP_CPDP_HEIGHT_FILTER_FRONT_FIRING.
     * In order to properly set the height filter mode, the height filter
     * must be enabled. The height filter switch can be overriden. */
    if (!height_speakers_present)
        u->dynamic_params.height_filter_enable = 1;
    else
        u->dynamic_params.height_filter_enable = 0;

}

/**
 * @brief Update the DAP processing module with parameter changes
 */
uint64_t MediaPlayerPrivate::dlb_dap_update_static (struct dap_dbus_handle *u, GstElement *dap, gst_dolby_graph_type_t dolby_graph )
{
    if (NULL == dap) {
        ADK_LOG_ERROR("%s dap element is not present", __func__);
        return 0; //TBD ensure '0' is not a valid output_spkr_mask
	}

    /* All dynamic properties will be handled as they are set, hence removed from this function */
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Enter dlb_dap_update_static\n");

    /* DAP prop set */
    dap_params_t dap_params;
    uint64_t output_spkr_mask;
    /* This will ensure that only the static properties that are modified are set */
    /* NOTE: please keeep the sequence for the following properties in order:
        endpoint, virt_mode , XML */
    memset(&dap_params, 0, sizeof(dap_params_t));
    dlb_dap_channel_format_t out_ch_fmt;

    if(u->static_params.endpoint_name_set) {
        gchar *strval;
        ADK_LOG_DEBUG("%s, " LOGTAG " %s u->static_params.endpoint_name is : %s",
            app_name_.c_str(), __func__, u->static_params.endpoint_name.c_str());
        g_object_set(G_OBJECT(dap), "xml-endpoint", u->static_params.endpoint_name.c_str(), NULL );
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Retrieving the endpoint name from DAP context\n");
        ADK_LOG_DEBUG("%s, " LOGTAG " %s Retrieving the endpoint name from DAP context",
            app_name_.c_str(), __func__);
        g_object_get(G_OBJECT(dap), "xml-endpoint", &strval, NULL );
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "endpoint name in DAP context is  = %s\n", strval);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "endpoint name in DBus context is  = %s\n", u->static_params.endpoint_name.c_str());
        ADK_LOG_DEBUG("%s, " LOGTAG " %s endpoint name in DAP context is  = %s",
            app_name_.c_str(), __func__, strval);
        ADK_LOG_DEBUG("%s, " LOGTAG " %s endpoint name in DBus context is  = %s",
            app_name_.c_str(), __func__, u->static_params.endpoint_name.c_str());
        if(strval != NULL) {
            if (!strcmp(strval, u->static_params.endpoint_name.c_str())){
                u->static_params.endpoint_name_success = true;
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "endpoint name set as per user\n");
                ADK_LOG_DEBUG("%s, " LOGTAG " %s endpoint name set as per user",
                    app_name_.c_str(), __func__);
            }
        }
        if (!u->static_params.endpoint_name_success) {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "failed to set endpoint name\n");
            ADK_LOG_ERROR("%s, " LOGTAG " %s failed to set endpoint name",
                app_name_.c_str(), __func__);
        }
        /* xml-endpoint property will be set only when user sets a new endpoint */
        u->static_params.endpoint_name_set = false;
        g_free (strval);
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, " DAP virtualisation mode set to : %d ",u->static_params.virt_mode);
    g_object_set(G_OBJECT(dap), "virtualizer-enable", u->static_params.virt_mode, NULL );
    /* xml file parsing checked. If an XML file is set by DBus, always check it */
    if (u->static_params.xml_file_set) {
        gchar *strval;
        unsigned char dap_property_value_byte;
        ADK_LOG_DEBUG("%s, " LOGTAG " %s u->static_params.xml_file_name is : %s",
            app_name_.c_str(), __func__, u->static_params.xml_file_name.c_str());
        g_object_set(G_OBJECT(dap), "xml-file-location", u->static_params.xml_file_name.c_str(), NULL );
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Retrieving the xml file from DAP context\n");
        ADK_LOG_DEBUG("%s, " LOGTAG " %s Retrieving the xml file from DAP context",
            app_name_.c_str(), __func__);
        g_object_get(G_OBJECT(dap), "xml-file-location", &strval, NULL );
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "xml file in DAP context is  = %s\n", strval);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "xml file in DBus context is  = %s\n", u->static_params.xml_file_name.c_str());
        ADK_LOG_DEBUG("%s, " LOGTAG " %s xml file in DAP context is  = %s",
            app_name_.c_str(), __func__, strval);
        ADK_LOG_DEBUG("%s, " LOGTAG " %s xml file in DBus context is  = %s",
            app_name_.c_str(), __func__, u->static_params.xml_file_name.c_str());
        if(strval != NULL) {
            if (!strcmp(strval, u->static_params.xml_file_name.c_str())){
                u->static_params.xml_file_success = true;
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "xml file successfully parsed\n");
                ADK_LOG_DEBUG("%s, " LOGTAG " %s xml file successfully parsed",
                    app_name_.c_str(), __func__);
                /* DAP profile needs to be set after the XML file is parsed */
                g_object_set(G_OBJECT(dap), "dap-profile", u->dynamic_params.mode, NULL );
                UpdateVolumeRelatedPropsOnDapModeUpdate(u->dynamic_params.mode);
            }
        }
        if (!u->static_params.xml_file_success) {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "xml file parse failed\n");
            ADK_LOG_ERROR("%s, " LOGTAG " %s xml file parse failed", app_name_.c_str(), __func__);
        }
        /* xml-file-location property will be set only when user sets a new xml file name */
        u->static_params.xml_file_set = false;
        g_free (strval);
    }

    dlb_dap_get_channel_format_ar_mask(u->static_params.speakers, &out_ch_fmt);

    dap_params.is_output_mode_set = 1;

    /* validate the speaker-mask and update dap property */
    output_spkr_mask = set_dap_output_speaker_mask(dolby_graph,u->static_params.speakers);
    GST_CAT_DEBUG(GST_CAT_DEFAULT," Dap output-speaker-mask set to %lld ",output_spkr_mask);
    g_object_set(G_OBJECT(dap), "output-speaker-mask",output_spkr_mask, NULL );


    /* While these parameters are run-time configurable in DAP, they are not
     * meant to be exposed to the end user. So, these parameters are considered
     * static and set only when DAP is initialized. */

    /* update virtualisation angles only for regular graph and if virtualisation  mode is set as SPEAKER mode */
    if ( GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP == dolby_graph && DATMOS_VIRT_SPEAKER == u->static_params.virt_mode )
        dap_update_virtualisation_mode( output_spkr_mask,u);

    dap_params.height_filter_mode = get_dap_height_filter_mode(u->static_params.speakers, u->static_params.virt_mode,
                                                               u->dynamic_params.height_filter_enable);
    /* Set properties of DAP */
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP params height filter set to %d", dap_params.height_filter_mode);
    g_object_set(G_OBJECT(dap), "height-filter", dap_params.height_filter_mode, NULL );
    dap_params.rear_height_filter_mode = dap_params.height_filter_mode;

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP params rear height filter set to %d", dap_params.rear_height_filter_mode);
    g_object_set(G_OBJECT(dap), "rear-height-filter", dap_params.rear_height_filter_mode, NULL );

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP params virtualizer angles set");

    dap_params.virtualizer.virtualizer_height_speaker_angle = u->static_params.height_angle;
    dap_params.virtualizer.is_valid_virtualizer_height_speaker_angle = 1;

    dap_params.virtualizer.virtualizer_front_speaker_angle = u->static_params.front_angle;
    dap_params.virtualizer.is_valid_virtualizer_front_speaker_angle = 1;

    dap_params.virtualizer.virtualizer_surround_speaker_angle = u->static_params.surr_angle;
    dap_params.virtualizer.is_valid_virtualizer_surround_speaker_angle = 1;

    dap_params.virtualizer.virtualizer_rear_surround_speaker_angle = u->static_params.rear_surr_angle;
    dap_params.virtualizer.is_valid_virtualizer_rear_surround_speaker_angle = 1;

    dap_params.virtualizer.virtualizer_rear_height_speaker_angle = u->static_params.rear_height_angle;
    dap_params.virtualizer.is_valid_virtualizer_rear_height_speaker_angle = 1;

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "\t{ virtualizer height speaker_angle = %d", dap_params.virtualizer.virtualizer_height_speaker_angle);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "\t  virtualizer front speaker angle = %d", dap_params.virtualizer.virtualizer_front_speaker_angle);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "\t  virtualizer surround speaker angle= %d", dap_params.virtualizer.virtualizer_surround_speaker_angle);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "\t  virtualizer rear surround speaker angle = %d", dap_params.virtualizer.virtualizer_rear_surround_speaker_angle);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "\t  virtualizer rear height speaker angle = %d }", dap_params.virtualizer.virtualizer_rear_height_speaker_angle);
    g_object_set(G_OBJECT(dap), "virtualizer", &dap_params.virtualizer, NULL );

    /* Bass extraction */
    dap_params.bass_extraction_enable = u->static_params.b_bass_extraction_enable;
    dap_params.bass_extraction_cutoff_freq = u->static_params.bass_cutoff;
    dap_params.bass_extraction_lfe_gain = u->static_params.bass_lfe_gain;

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP params bass extraction = %d", dap_params.bass_extraction_enable);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "DAP params bass extraction cutoff freq = %d", dap_params.bass_extraction_cutoff_freq);
    g_object_set(G_OBJECT(dap), "bass-extraction-enable", dap_params.bass_extraction_enable, NULL );
    g_object_set(G_OBJECT(dap), "bass-extraction-cutoff-freq", dap_params.bass_extraction_cutoff_freq,
                 NULL );
    g_object_set(G_OBJECT(dap), "bass-extraction-lfe-gain", dap_params.bass_extraction_lfe_gain,
                 NULL );

    return output_spkr_mask;
}

void MediaPlayerPrivate::dlb_dap_update_dynamic (struct dap_dbus_handle *u, GstElement *dap)
{
    if (NULL == dap) {
        ADK_LOG_ERROR("%s dap element is not present", __func__);
        return;
	}

    dap_params_t dap_params;
    int idx = 0;
    static const unsigned int ieq_nb_bands = 20;
    static const unsigned int ieq_band_centers[] = { 65, 136, 223, 332, 467, 634, 841, 1098, 1416, 1812, 2302, 2909,
                                                     3663, 4598, 5756, 7194, 8976, 11186, 13927, 17326 };
    static const int ieq_band_targets[] = { 117, 133, 188, 176, 141, 149, 175, 185, 185, 200, 236, 242, 228, 213, 182,
                                            132, 110, 68, -27, -240 };

    int volume_modeler_calibration ;
    int32_t height_filter_mode;
    memset(&dap_params, 0, sizeof(dap_params_t));

    g_object_set(G_OBJECT(dap), "dap-profile", u->dynamic_params.mode, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT,"dlb_dap_update_dynamic: dap-profile property set to %d", u->dynamic_params.mode);
    UpdateVolumeRelatedPropsOnDapModeUpdate(u->dynamic_params.mode);

    volume_modeler_calibration = (int) (u->dynamic_params.vmcal
                                                 * (1 << QAP_DAP_CPDP_VOLUME_MODELER_CALIBRATION_FRAC_BITS));
    g_object_set(G_OBJECT(dap), "volume-modeler-calibration", volume_modeler_calibration, NULL);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: vmcal = %lf", u->dynamic_params.vmcal);
    g_object_set(G_OBJECT(dap), "surround-decoder-enable", u->dynamic_params.b_surroundmode, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: Surround Mode %d", u->dynamic_params.b_surroundmode);
    g_object_set(G_OBJECT(dap), "surround-decoder-center-spreading-enable", u->dynamic_params.b_surroundcenterspread, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: Surround Center Spread %d", u->dynamic_params.b_surroundcenterspread);
    g_object_set(G_OBJECT(dap), "surround-boost", u->dynamic_params.surround_boost, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: surround boost = %u", u->dynamic_params.surround_boost);

    g_object_set(G_OBJECT(dap), "volume-modeler-enable", u->dynamic_params.b_volume_modeler, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: b_volume_modeler = %u", u->dynamic_params.b_volume_modeler);
    g_object_set(G_OBJECT(dap), "calibration-boost", u->dynamic_params.volume_cal_boost, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: volume_cal_boost = %u", u->dynamic_params.volume_cal_boost);
    g_object_set(G_OBJECT(dap), "volume-boost", u->dynamic_params.vol_max_boost, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: vol_max_boost = %u", u->dynamic_params.vol_max_boost);

    g_object_set(G_OBJECT(dap), "pregain", u->dynamic_params.pregain, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: pregain = %d", u->dynamic_params.pregain);
    g_object_set(G_OBJECT(dap), "post-gain", u->dynamic_params.post_gain, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: post_gain = %d", u->dynamic_params.post_gain);
    g_object_set(G_OBJECT(dap), "system-gain", u->dynamic_params.system_gain, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT,"dlb_dap_update_dynamic: system_gain : %d", u->dynamic_params.system_gain);

    g_object_set(G_OBJECT(dap), "disable-mi-process", u->dynamic_params.b_media_intelligence, NULL );
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: b_media_intelligence = %u", u->dynamic_params.b_media_intelligence);

    dap_params.de_var.dialog_enhancer_enable = u->dynamic_params.b_dialog_enhancer;
    dap_params.de_var.is_valid_de_en = 1;
    dap_params.de_var.dialog_enhance_amt = u->dynamic_params.dialog_enhancer_amount;
    dap_params.de_var.is_valid_de_amt = 1;
    dap_params.de_var.dialog_enhance_ducking_amt = u->dynamic_params.dialog_enhancer_ducking;
    dap_params.de_var.is_valid_de_ducking = 1;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: b_dialog_enhancer = %u", u->dynamic_params.b_dialog_enhancer);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: dialog_enhancer_amount = %u", u->dynamic_params.dialog_enhancer_amount);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: dialog_enhancer_ducking = %u", u->dynamic_params.dialog_enhancer_ducking);
    g_object_set(G_OBJECT(dap), "dialog-enhancer", &dap_params.de_var, NULL );

    dap_params.audio_regulator.regulator_enable = u->dynamic_params.audio_regulator_en;
    dap_params.audio_regulator.is_valid_regulator_enable = 1;
    dap_params.audio_regulator.regulator_relaxation_amount = u->dynamic_params.audio_regulator_relaxation_amount;
    dap_params.audio_regulator.is_valid_regulator_relaxation_amount = 1;
    dap_params.audio_regulator.regulator_speaker_dist_enable = u->dynamic_params.audio_regulator_speaker_dist_en;
    dap_params.audio_regulator.is_valid_regulator_speaker_dist_enable = 1;
    dap_params.audio_regulator.regulator_timbre_preservation = u->dynamic_params.audio_regulator_timbre_preservation;
    dap_params.audio_regulator.is_valid_regulator_timbre_preservation = 1;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: audio_regulator_en = %u", u->dynamic_params.audio_regulator_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: audio_regulator_relaxation_amount = %u", u->dynamic_params.audio_regulator_relaxation_amount);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: audio_regulator_speaker_dist_en = %u", u->dynamic_params.audio_regulator_speaker_dist_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: audio_regulator_timbre_preservation= %u", u->dynamic_params.audio_regulator_timbre_preservation);
    g_object_set(G_OBJECT(dap), "audio-regulator", &dap_params.audio_regulator, NULL );

    dap_params.volume.volume_leveler_enable = u->dynamic_params.volume_leveler_en;
    dap_params.volume.is_valid_vol_lev_en = 1;
    dap_params.volume.volume_leveler_amount = u->dynamic_params.volume_leveler_amount;
    dap_params.volume.is_valid_vol_lev_amt = 1;
    dap_params.volume.volume_leveler_in_target = u->dynamic_params.volume_leveler_in_target;
    dap_params.volume.is_valid_vol_lev_in_target = 1;
    dap_params.volume.volume_leveler_out_target = u->dynamic_params.volume_leveler_out_target;
    dap_params.volume.is_valid_vol_lev_out_target = 1;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: volume_leveler_en = %u", u->dynamic_params.volume_leveler_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: volume_leveler_amount = %u", u->dynamic_params.volume_leveler_amount);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: volume_leveler_in_target = %d", u->dynamic_params.volume_leveler_in_target);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: volume_leveler_out_target = %d", u->dynamic_params.volume_leveler_out_target);
    g_object_set(G_OBJECT(dap), "volume-leveler", &dap_params.volume, NULL );

    dap_params.intelligent_equalizer.ieq_bands_set.num_bands = ieq_nb_bands;
    for (idx = 0; idx < (int) ieq_nb_bands; idx++) {
        dap_params.intelligent_equalizer.ieq_bands_set.band_centers[idx] = ieq_band_centers[idx];
        dap_params.intelligent_equalizer.ieq_bands_set.band_targets[idx] = ieq_band_targets[idx];
    }
    dap_params.intelligent_equalizer.is_valid_ieq_bands_set = 1;
    dap_params.intelligent_equalizer.ieq_en = u->dynamic_params.intelligent_equalizer_en;
    dap_params.intelligent_equalizer.is_valid_ieq_en = 1;
    dap_params.intelligent_equalizer.ieq_set = u->dynamic_params.intelligent_equalizer_amount;
    dap_params.intelligent_equalizer.is_valid_ieq_set = 1;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: intelligent_equalizer_en = %u", u->dynamic_params.intelligent_equalizer_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: intelligent_equalizer_amount = %u", u->dynamic_params.intelligent_equalizer_amount);
    g_object_set(G_OBJECT(dap), "intelligent-equilizer", &dap_params.intelligent_equalizer, NULL );

    dap_params.media_intelligence.mi_vol_leveler_en = u->dynamic_params.mi_vol_leveler_en;
    dap_params.media_intelligence.is_valid_mi_vol_leveler = 1;
    dap_params.media_intelligence.mi_ieq_en = u->dynamic_params.mi_ieq_en;
    dap_params.media_intelligence.is_valid_mi_ieq = 1;
    dap_params.media_intelligence.mi_dialog_enhancer_en = u->dynamic_params.mi_dialog_enhancer_en;
    dap_params.media_intelligence.is_valid_mi_dialog_enhancer = 1;
    dap_params.media_intelligence.mi_surround_boost_en = u->dynamic_params.mi_surround_boost_en;
    dap_params.media_intelligence.is_valid_mi_surround_boost = 1;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: mi_ieq_en = %u", u->dynamic_params.mi_ieq_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: mi_dialog_enhancer_en = %u", u->dynamic_params.mi_dialog_enhancer_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: mi_surround_boost_en = %u", u->dynamic_params.mi_surround_boost_en);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: b_bass_enhancement_enable = %u", u->dynamic_params.b_bass_enhancement_enable);
    g_object_set(G_OBJECT(dap), "media-intelligence", &dap_params.media_intelligence, NULL );

    dap_params.bass_enhancer.bass_enhancer_enable = u->dynamic_params.b_bass_enhancement_enable;
    dap_params.bass_enhancer.is_valid_bass_enhancer_enable = 1;
    dap_params.bass_enhancer.bass_enhancer_boost_set = u->dynamic_params.bass_enhancement_boost;
    dap_params.bass_enhancer.is_valid_bass_enhancer_boost_set = 1;
    dap_params.bass_enhancer.bass_enhancer_cutoff_freq = u->dynamic_params.bass_enhancement_cutoff_freq;
    dap_params.bass_enhancer.is_valid_bass_enhancer_cutoff_freq = 1;
    dap_params.bass_enhancer.bass_enhancer_width_set = u->dynamic_params.bass_enhancement_width;
    dap_params.bass_enhancer.is_valid_bass_enhancer_width_set = 1;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: b_bass_enhancement_enable = %u", u->dynamic_params.b_bass_enhancement_enable);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: bass_enhancement_boost = %u", u->dynamic_params.bass_enhancement_boost);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: bass_enhancement_cutoff_freq = %u", u->dynamic_params.bass_enhancement_cutoff_freq);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "dlb_dap_update_dynamic: bass_enhancement_width = %u", u->dynamic_params.bass_enhancement_width);
    g_object_set(G_OBJECT(dap), "bass-enhancer", &dap_params.bass_enhancer, NULL );
}

/*validate speaker-mask for Extended Graph */
int MediaPlayerPrivate::validate_extended_graph_spkr_mask ( uint64_t spkr_mask ) {
   int ret = 0;
   switch( spkr_mask ) {
           /* ****** 4.x.x ****** */
      case AR_SPEAKER_402_FH_EXT_MASK :
      case AR_SPEAKER_412_FH_EXT_MASK :
      case AR_SPEAKER_404_TFRH_EXT_MASK :
      case AR_SPEAKER_414_TFRH_EXT_MASK :
      case AR_SPEAKER_404_FHTR_EXT_MASK :
      case AR_SPEAKER_414_FHTR_EXT_MASK :
      case AR_SPEAKER_404_FHRH_EXT_MASK :
      case AR_SPEAKER_414_FHRH_EXT_MASK :
      case AR_SPEAKER_404_TFTM_EXT_MASK :
      case AR_SPEAKER_414_TFTM_EXT_MASK :
      case AR_SPEAKER_404_FHTM_EXT_MASK :
      case AR_SPEAKER_414_FHTM_EXT_MASK :
      case AR_SPEAKER_404_TMTR_EXT_MASK :
      case AR_SPEAKER_414_TMTR_EXT_MASK :
      case AR_SPEAKER_404_TMRH_EXT_MASK :
      case AR_SPEAKER_414_TMRH_EXT_MASK :
            /* ****** 5.x.x ****** */
      case AR_SPEAKER_502_FH_EXT_MASK :
      case AR_SPEAKER_512_FH_EXT_MASK :
      case AR_SPEAKER_504_TFRH_EXT_MASK :
      case AR_SPEAKER_514_TFRH_EXT_MASK :
      case AR_SPEAKER_504_FHTR_EXT_MASK :
      case AR_SPEAKER_514_FHTR_EXT_MASK :
      case AR_SPEAKER_504_FHRH_EXT_MASK :
      case AR_SPEAKER_514_FHRH_EXT_MASK :
      case AR_SPEAKER_504_TFTM_EXT_MASK :
      case AR_SPEAKER_514_TFTM_EXT_MASK :
      case AR_SPEAKER_504_FHTM_EXT_MASK :
      case AR_SPEAKER_514_FHTM_EXT_MASK :
      case AR_SPEAKER_504_TMTR_EXT_MASK :
      case AR_SPEAKER_514_TMTR_EXT_MASK :
      case AR_SPEAKER_504_TMRH_EXT_MASK :
      case AR_SPEAKER_514_TMRH_EXT_MASK :
            /* ****** 6.x.x ****** */
      case AR_SPEAKER_602_FH_EXT_MASK :
      case AR_SPEAKER_612_FH_EXT_MASK :
      case AR_SPEAKER_604_TFRH_EXT_MASK :
      case AR_SPEAKER_614_TFRH_EXT_MASK :
      case AR_SPEAKER_604_FHTR_EXT_MASK :
      case AR_SPEAKER_614_FHTR_EXT_MASK :
      case AR_SPEAKER_604_FHRH_EXT_MASK :
      case AR_SPEAKER_614_FHRH_EXT_MASK :
      case AR_SPEAKER_604_TFTM_EXT_MASK :
      case AR_SPEAKER_614_TFTM_EXT_MASK :
      case AR_SPEAKER_604_FHTM_EXT_MASK :
      case AR_SPEAKER_614_FHTM_EXT_MASK :
      case AR_SPEAKER_604_TMTR_EXT_MASK :
      case AR_SPEAKER_614_TMTR_EXT_MASK :
      case AR_SPEAKER_604_TMRH_EXT_MASK :
      case AR_SPEAKER_614_TMRH_EXT_MASK :
            /* ****** 7.x.x ****** */
      case AR_SPEAKER_702_FH_EXT_MASK :
      case AR_SPEAKER_712_FH_EXT_MASK :
      case AR_SPEAKER_704_TFRH_EXT_MASK :
      case AR_SPEAKER_714_TFRH_EXT_MASK :
      case AR_SPEAKER_704_FHTR_EXT_MASK :
      case AR_SPEAKER_714_FHTR_EXT_MASK :
      case AR_SPEAKER_704_FHRH_EXT_MASK :
      case AR_SPEAKER_714_FHRH_EXT_MASK :
      case AR_SPEAKER_704_TFTM_EXT_MASK :
      case AR_SPEAKER_714_TFTM_EXT_MASK :
      case AR_SPEAKER_704_FHTM_EXT_MASK :
      case AR_SPEAKER_714_FHTM_EXT_MASK :
      case AR_SPEAKER_704_TMTR_EXT_MASK :
      case AR_SPEAKER_714_TMTR_EXT_MASK :
      case AR_SPEAKER_704_TMRH_EXT_MASK :
      case AR_SPEAKER_714_TMRH_EXT_MASK :
          /* ****** 9.1.6 ****** */
      case AR_SPEAKER_916_TFTMTR_EXT_MASK :
          break;
      default:
             GST_CAT_DEBUG(GST_CAT_DEFAULT, "Invalid speaker-mask for Extended Graph! Not Supported\n");
             ret = -1;
    }
   return ret;
}

/* Based on spkr-mask and DAP properties OAR speaker-bitfield property has to be mapped*/
uint64_t set_oar_speaker_bitfield ( gst_dolby_graph_type_t  graph_type , uint64_t speaker_bitfield , int virt_mode  )
{
  /* Remove single height speaker from mask and add LRtm */
    if (speaker_bitfield & AR_SPEAKER_SH_MASK)
    {
        speaker_bitfield &= ~AR_SPEAKER_SH_MASK;
        speaker_bitfield |= AR_SPEAKER_LTM_RTM_MASK;
    }

    if ( GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP == graph_type )
    {
        if (virt_mode == DATMOS_VIRT_SPEAKER)
        {
                /* Flag indicating surrounds speakers presence in output configuration */
            int surr_speakers_present = (speaker_bitfield & AR_SPEAKER_LS_RS_MASK);
            /* Flag indicating surrounds speakers presence in output configuration */
            int rear_surr_speakers_present = (speaker_bitfield & AR_SPEAKER_LRS_RRS_MASK);
            /* Flag indicating height speakers presence in output configuration */
            int height_speakers_present = (speaker_bitfield & AR_SPEAKER_HEIGHTS_MASK);

            /* 6.x VH, 6.x VH+SB, 6.x.2 SB, 6.x.4 SB, 7.x VH, 7.x VH+SB, 7.x.2 SB, 7.x.4 SB */
            if (rear_surr_speakers_present)
            {
                speaker_bitfield = AR_SPEAKER_714_MASK;
            }
            /* 4.x VH, 5.x VH, 4.x.2, 5.x.2 4.x.4, 5.x.4 */
            else if (surr_speakers_present)
            {
                /* 4.x.4, 5.x.4 */
                if (speaker_bitfield & AR_SPEAKER_LTR_RTR_MASK)
                {
                    speaker_bitfield = AR_SPEAKER_514_MASK;
                }
                /* 4.x VH, 5.x VH, 4.x.2, 5.x.2 */
                else
                {
                    speaker_bitfield = height_speakers_present ? AR_SPEAKER_512_MASK : AR_SPEAKER_514_MASK;
                }
            }
            /* 2.0 VH, 2.x.2, , 3.x VH, 3.x.2 */
            else
            {
                speaker_bitfield = AR_SPEAKER_512_MASK;
            }
        }
        /* If Headphone virtualization is enabled set OAR to 7.1.2 */
        else if (virt_mode == DATMOS_VIRT_HEADPHONE)
        {
            speaker_bitfield = AR_SPEAKER_712_MASK;
        }
        /* Virtualization disabled */
        else
        {
                /* OAR speaker configuration w/ or wo/ lfe are the same with the exception of 2.0 */
            if (speaker_bitfield != AR_SPEAKER_20_MASK)
                speaker_bitfield |= AR_SPEAKER_LFE_MASK;

            switch (speaker_bitfield)
            {
            case AR_SPEAKER_20_MASK:
                speaker_bitfield = AR_SPEAKER_20_MASK;
                break;
            case AR_SPEAKER_21_MASK:
            case AR_SPEAKER_31_MASK:
            case AR_SPEAKER_41_MASK:
            case AR_SPEAKER_51_MASK:
                speaker_bitfield = AR_SPEAKER_51_MASK;
                break;
            case AR_SPEAKER_61_MASK:
            case AR_SPEAKER_71_MASK:
                speaker_bitfield = AR_SPEAKER_71_MASK;
                break;
            case AR_SPEAKER_212_MASK:
            case AR_SPEAKER_312_MASK:
            case AR_SPEAKER_412_MASK:
            case AR_SPEAKER_512_MASK:
                speaker_bitfield = AR_SPEAKER_512_MASK;
                break;
            case AR_SPEAKER_414_MASK:
            case AR_SPEAKER_514_MASK:
                speaker_bitfield = AR_SPEAKER_514_MASK;
                break;
            case AR_SPEAKER_612_MASK:
            case AR_SPEAKER_712_MASK:
                speaker_bitfield = AR_SPEAKER_712_MASK;
                break;
            case AR_SPEAKER_614_MASK:
            case AR_SPEAKER_714_MASK:
                speaker_bitfield = AR_SPEAKER_714_MASK;
                break;
            default:
                GST_CAT_DEBUG(GST_CAT_DEFAULT,"OAR init params: invalid config");
            }
        }
    }
    /* Graph is extended graph, return the speaker-bitfield as it is */
    return speaker_bitfield;

}


void MediaPlayerPrivate::InitDolbyRelated(){
    g_print("CHECK Enter %s", __func__);
    g_print("%s:%d IS DRC present:%d\n", __func__,  __LINE__, disable_drc_);

    if (!is_doldy_direct_decoding_enabled_) {
        if (-1 == validate_extended_graph_spkr_mask(spkr_mask_)){
            ADK_LOG_INFO(LOGTAG "identified graph is regular\n");
            dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP;
        } else {
            ADK_LOG_INFO(LOGTAG "identified graph is extended\n");
            dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR;
        }
    }
    dap_props.static_params.speakers = spkr_mask_;
    dap_props.static_params.is_speakers_updated = false;
    ADK_LOG_INFO(LOGTAG "IF: before spkr-mask is updated %llu\n", spkr_mask_);
    /* For regular graph there is a limited set of speaker-mask, if the mask is not valid wil get
        set to 5.1.2 and OAR has to be updated*/
    //spkr_mask_ = dlb_dap_update_static (&dap_props, dap_, dolby_graph_);
    if ( dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP && dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP  ){
        spkr_mask_ = dlb_dap_update_static (&dap_props, dap_, dolby_graph_);
        ADK_LOG_INFO(LOGTAG "IF: identified spkr-mask is %llu\n", spkr_mask_);
    } else {
        dlb_dap_update_static (&dap_props, dap_, dolby_graph_);
        ADK_LOG_INFO(LOGTAG "ELSE: identified spkr-mask is %llu\n", spkr_mask_);
    }

    g_print("IN DolBY:- dolby_graph_ :%d\n", dolby_graph_);
    g_print("IN DolBY:- spkr_mask_ :%llu\n", spkr_mask_);
    g_print("IN Dolby:- dap_props.static_params.virt_mode :%d\n", dap_props.static_params.virt_mode);
     guint64 speaker_bitfield= set_oar_speaker_bitfield(dolby_graph_,spkr_mask_,dap_props.static_params.virt_mode );
    ADK_LOG_DEBUG(LOGTAG " IN DolBY:- oar speaker bitfield set to %llu\n",speaker_bitfield);
     GST_CAT_DEBUG(GST_CAT_DEFAULT," oar speaker bitfield set to %lld",speaker_bitfield);
     g_object_set(G_OBJECT(oar_), "speaker-bitfield", speaker_bitfield, NULL);
     /* Set property only for extended graph.
        these properties are required to beset when
        the playback is channel based content */
     if ( dolby_graph_ == GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR ) {
        g_object_set(G_OBJECT(oar_), "oamd-encode-enable", true,"upmixenable",true,NULL);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "OAR: oamd-encode-enable and upmixenable set to true" );
        g_print("OAR: oamd-encode-enable and upmixenable set to true" );
     } else {
        g_object_set(G_OBJECT(oar_), "oamd-encode-enable",false,"upmixenable",false,NULL);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "OAR: oamd-encode-enable and upmixenable set to false" );
        g_print("OAR: oamd-encode-enable and upmixenable set to false" );
     }
     g_print("CHECK Exit %s", __func__);
}

void MediaPlayerPrivate::ModifyDrcReferenceLevel(int melod_drc_vol){
    ADK_LOG_INFO(LOGTAG " In %s\n", __func__);
    DRCHelper("ref_level", &melod_drc_vol);
}

void MediaPlayerPrivate::UpdateVolumeRelatedPropsOnDapModeUpdate(int32_t mode) {
    ADK_LOG_DEBUG("%s, " LOGTAG " %s, mode is - %d", app_name_.c_str(), __func__, mode);

    if(is_live_src_){
        ADK_LOG_DEBUG(LOGTAG " The current mode of DAP is %d\n", mode);
        switch(mode){
            case DATMOS_DAP_MOVIE:
            case DATMOS_DAP_MUSIC:
            case DATMOS_DAP_NIGHT:
            case DATMOS_DAP_OFF:
                ModifyDrcReferenceLevel(-29);
                break;
            default:
                ADK_LOG_DEBUG(LOGTAG "%d is not a supported mode for DAP\n", mode);
                break;
        }
    }
}

void MediaPlayerPrivate::ConfigureMatTuningMode() {
    ADK_LOG_INFO(LOGTAG " In %s\n", __func__);

    if (livesrc_decoders_.matdec) {
        ADK_LOG_INFO(LOGTAG "Setting tuning-mode, drc and loug mgmt for MAT\n");
        g_object_set(G_OBJECT(livesrc_decoders_.matdec), "tuning-mode", 1, "loud-mgmt", 0, "drc-mode", 0, NULL);
    }
}

void MediaPlayerPrivate::ResetMatTuningModeConfigure() {
    ADK_LOG_INFO(LOGTAG " In %s\n", __func__);

    if (livesrc_decoders_.matdec) {
        ADK_LOG_INFO(LOGTAG "Resetting tuning  params to default value\n");
        g_object_set(G_OBJECT(livesrc_decoders_.matdec), "tuning-mode", 0, "loud-mgmt", 1, "drc-mode", 0, NULL);
    }
}

/* reset all the properties set for direct-decoding */
void MediaPlayerPrivate::ResetDirectDecodingConfigure() {
    ADK_LOG_INFO(LOGTAG " In %s\n", __func__);

    /*remove bypass from all the post-processing elements */
    GstElement *element;
    if (dap_) {
        ADK_LOG_INFO(LOGTAG " reseting DAP\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT,"resetting DAP ");
        g_object_set(G_OBJECT(dap_), "pass-through", FALSE, NULL );
        is_dap_pass_through_ = false;
    }
    element = gst_bin_get_by_name(GST_BIN(pipeline_), "audioresampler");
    if (element) {
        ADK_LOG_INFO(LOGTAG " reseting Audioresampler\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT,"resetting Audioresampler ");
        g_object_set(G_OBJECT(element), "bypass", FALSE, NULL );
    }
    element = gst_bin_get_by_name(GST_BIN(pipeline_), "datdownmix");
    if (element) {
        ADK_LOG_INFO(LOGTAG " reseting Downmixer\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT,"resetting Downmixer ");
        g_object_set(G_OBJECT(element), "bypass", FALSE,"matpcmmode",FALSE,NULL );
    }

    /* re-configure decoders */
    if (livesrc_decoders_.thdec) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " reseting thdec ");
        ADK_LOG_INFO(LOGTAG " reseting thdec\n");
        g_object_set(G_OBJECT(livesrc_decoders_.thdec), "direct-decode-enable", FALSE,
           "channel-config", 0, "lfe", 1, NULL);
    }

    if (livesrc_decoders_.ddpdec) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "reseting ddpdec ");
        ADK_LOG_INFO(LOGTAG " reseting ddpdec\n");
        g_object_set(G_OBJECT(livesrc_decoders_.ddpdec), "direct-decode-enable", FALSE,
           "joc-enable", TRUE, "running-mode", 3, "channel-config", -1, "lfe", 1, NULL);
    }
}


void MediaPlayerPrivate::DirectDecodingConfigure(uint64_t *ch_mask) {
    ADK_LOG_INFO(LOGTAG " In %s\n", __func__);
    GstElement *element;
    element = gst_bin_get_by_name(GST_BIN(pipeline_), "audioresampler");
    /* set audioresampler and DAP to bypass */
    if (element){
        ADK_LOG_INFO(LOGTAG " audioresampler is made bypass\n");
        g_object_set(G_OBJECT(element), "bypass", TRUE, NULL );
    }
    if (gst_bin_get_by_name(GST_BIN(pipeline_), "dap")) {
        ADK_LOG_INFO(LOGTAG " dap is made pass-through\n");
        g_object_set(G_OBJECT(dap_), "pass-through", TRUE, NULL );
        is_dap_pass_through_ = true;
    }
    element = gst_bin_get_by_name(GST_BIN(pipeline_), "datdownmix");
    direct_decoding_config_t direct_dec_params = {0};
    if (livesrc_decoders_.ddpdec) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Setting DDP for direct-decoding mode");
        ADK_LOG_INFO(LOGTAG " Setting DDP for direct-decoding mode\n");
        SetDirectDecodingCHConfig(ch_mask, &direct_dec_params, GST_CODEC_TYPE_DDP);
        /* Set Ddpdec for direct-decoding */
        g_object_set(G_OBJECT(livesrc_decoders_.ddpdec), "direct-decode-enable", TRUE, "joc-enable", FALSE, "running-mode", 0, "channel-config",
            direct_dec_params.dec_ch_config, "lfe", direct_dec_params.v_lfe, NULL);
        g_object_set(G_OBJECT(element), "bypass", direct_dec_params.dmx_bypass, "speakers",
            direct_dec_params.dmx_config, "matpcmmode", FALSE, NULL);
    } else{
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby Digital Plus decoder not found! No direct decoding mode will be supported!");
        ADK_LOG_WARNING(LOGTAG "Dolby Digital Plus decoder not found! No direct decoding mode will be supported!\n");
    }

    if (livesrc_decoders_.matdec) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Setting MAT for direct-decoding mode");
        ADK_LOG_INFO(LOGTAG " Setting MAT for direct-decoding mode\n");
        SetDirectDecodingCHConfig(ch_mask, &direct_dec_params, GST_CODEC_TYPE_MAT);
    } else{
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby MAT decoder not found! No direct decoding mode will be supported!");
        ADK_LOG_WARNING(LOGTAG "Dolby MAT decoder not found! No direct decoding mode will be supported!\n");
    }

    if (livesrc_decoders_.matdec && livesrc_decoders_.thdec) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Setting TrueHD for direct-decoding mode");
        ADK_LOG_INFO(LOGTAG "Setting TrueHD for direct-decoding mode\n");
        SetDirectDecodingCHConfig(ch_mask, &direct_dec_params, GST_CODEC_TYPE_THD);
        /* Set Thdec for direct-decoding */
        g_object_set(G_OBJECT(livesrc_decoders_.thdec), "direct-decode-enable", TRUE, "channel-config",
            direct_dec_params.dec_ch_config, "lfe", direct_dec_params.v_lfe, NULL);
        g_object_set(G_OBJECT(element), "bypass", direct_dec_params.dmx_bypass, "speakers",
            direct_dec_params.dmx_config, "matpcmmode", FALSE, NULL);
    } else {
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby MAT/THD decoder not found! No direct decoding mode will be supported!");
        ADK_LOG_WARNING(LOGTAG "Dolby MAT/THD decoder not found! No direct decoding mode will be supported!\n");
    }

    if (oar_) {
        /* OAR has to be set for MAT- ATMOS and TrueHD -ATMOS (for 6.x) */
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "OAR will be bypassed in most cases for direct-decoding mode ...");
        ADK_LOG_INFO(LOGTAG " OAR will be bypassed in most cases for direct-decoding mode ...\n");
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "OAR speaker-bitfield set to %lld", *ch_mask);
        ADK_LOG_INFO(LOGTAG " OAR speaker-bitfield set to %lld\n", *ch_mask);
        g_object_set(G_OBJECT(oar_), "speaker-bitfield", *ch_mask, NULL);
        GST_CAT_DEBUG(GST_CAT_DEFAULT, " OAR: oamd-encode-enable and upmixenable set to false");
        ADK_LOG_INFO(LOGTAG " OAR: oamd-encode-enable and upmixenable set to false\n");
        g_object_set(G_OBJECT(oar_), "oamd-encode-enable", false, "upmixenable", false, NULL);
    } else{
        ADK_LOG_WARNING(LOGTAG " Dolby OAR not found! No direct decoding mode will be supported!\n");
        GST_CAT_WARNING(GST_CAT_DEFAULT, "Dolby OAR not found! No direct decoding mode will be supported!");
    }
}
#endif
/* Set decoder and downmixier ch_config for direct-decoding mode */
void MediaPlayerPrivate::SetDirectDecodingCHConfig(uint64_t * ch_mask , direct_decoding_config_t *direct_dec_params,
    gst_codec_type_t codec_type ) {
    ADK_LOG_INFO(LOGTAG " In %s\n", __func__);
#ifdef MELOD_DOLBY_PP_PLUGINS
    switch (codec_type) {
        case GST_CODEC_TYPE_DDP :
        g_print("DDP decoder\n");
            direct_dec_params->dmx_bypass = 1;
            break;
        case GST_CODEC_TYPE_MAT :
            g_print("MAT decoder\n");
            direct_dec_params->dmx_bypass = 0;
            break;
        case GST_CODEC_TYPE_THD :
        /*exception case for TrueHD, decoder cannot set 6.1 or 6.0 channel mask
        *in this case, decoder sets 7.1 always and Downmixer gives out 6.x if PCM
        *or OAR gives 6.x if ATMOS */
            g_print("THD decoder\n");
            if ( *ch_mask == AR_SPEAKER_60_MASK || *ch_mask  == AR_SPEAKER_61_MASK ) {
                direct_dec_params->dec_ch_config=21;
                direct_dec_params->v_lfe=1;
                direct_dec_params->dmx_bypass = 0;
            } else
                direct_dec_params->dmx_bypass = 1;
            break;
        default :
            GST_CAT_DEBUG(GST_CAT_DEFAULT,"Direct Decoding mode, Not a dolby codec !");
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, Not a dolby codec !\n");
            return;
    }

    switch( *ch_mask ) {
        case AR_SPEAKER_20_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 2.0 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 2.0 channels ");
            direct_dec_params->dec_ch_config=2;
            direct_dec_params->v_lfe=0;
            direct_dec_params->dmx_config=0;
        }
            break;
        case AR_SPEAKER_21_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 2.1 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 2.1 channels ");
            direct_dec_params->dec_ch_config=2;
            direct_dec_params->v_lfe=1;
            direct_dec_params->dmx_config=1;
        }
            break;
        case AR_SPEAKER_30_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 3.0 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 3.0 channels ");
            direct_dec_params->dec_ch_config=3;
            direct_dec_params->v_lfe=0;
            direct_dec_params->dmx_config=4;
        }
            break;
        case AR_SPEAKER_31_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 3.1 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 3.1 channels ");
            direct_dec_params->dec_ch_config=3;
            direct_dec_params->v_lfe=1;
            direct_dec_params->dmx_config=5;
        }
            break;
        case AR_SPEAKER_40_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 4.0 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 4.0 channels ");
            direct_dec_params->dec_ch_config=6;
            direct_dec_params->v_lfe=0;
            direct_dec_params->dmx_config=8;
        }
            break;
        case AR_SPEAKER_41_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 4.1 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 4.1 channels ");
            direct_dec_params->dec_ch_config=6;
            direct_dec_params->v_lfe=1;
            direct_dec_params->dmx_config=9;
        }
            break;
        case AR_SPEAKER_50_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 5.0 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 5.0 channels ");
            direct_dec_params->dec_ch_config=7;
            direct_dec_params->v_lfe=0;
            direct_dec_params->dmx_config=14;
        }
            break;
        case AR_SPEAKER_51_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 5.1 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 5.1 channels ");
            direct_dec_params->dec_ch_config=7;
            direct_dec_params->v_lfe=1;
            direct_dec_params->dmx_config=15;
        }
            break;
        case AR_SPEAKER_60_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 6.0 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 6.0 channels ");
            if ( codec_type != GST_CODEC_TYPE_THD ) {
                direct_dec_params->dec_ch_config=16;
                direct_dec_params->v_lfe=0;
            }
            direct_dec_params->dmx_config=20;
        }
        break;
        case AR_SPEAKER_61_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 6.1 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 6.1 channels ");
            if ( codec_type != GST_CODEC_TYPE_THD ) {
                direct_dec_params->dec_ch_config=16;
                direct_dec_params->v_lfe=1;
            }
            direct_dec_params->dmx_config=21;
        }
            break;
        case AR_SPEAKER_70_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 7.0 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 7.0 channels ");
            direct_dec_params->dec_ch_config=21;
            direct_dec_params->v_lfe=0;
            direct_dec_params->dmx_config=26;
        }
            break;
        case AR_SPEAKER_71_MASK: {
            ADK_LOG_INFO(LOGTAG "Direct Decoding mode, speaker-mask set to 7.1 channels\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Direct Decoding mode, speaker-mask set to 7.1 channels ");
            direct_dec_params->dec_ch_config=21;
            direct_dec_params->v_lfe=1;
            direct_dec_params->dmx_config=27;
        }
            break;
        default :
            ADK_LOG_INFO(LOGTAG "Speaker-mask not supported for Direct-decoding mode! Setting mask to default 5.1\n");
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Speaker-mask not supported for Direct-decoding mode! Setting mask to default 5.1\n");
            *ch_mask = 15;
            direct_dec_params->dec_ch_config=7;
            direct_dec_params->v_lfe=1;
            direct_dec_params->dmx_config=15;
    }
#else
    GST_CAT_DEBUG(GST_CAT_DEFAULT,"Direct Decoding mode, Not a dolby codec !");
    ADK_LOG_INFO(LOGTAG "Direct Decoding mode, Not a dolby codec !\n");
    return;
#endif
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::SetIDECDolbyDirectDecodingEn(void *value, int *r){
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    if(*(static_cast<int32_t *>(value)) < 0){
        ADK_LOG_WARNING(LOGTAG " Enter the value to either enable(>=1) or disable(0)\n");
        *r = -1;
        return ;
    }
    ADK_LOG_INFO("%s, " LOGTAG " value %d is set for property DolbyDirectDecodingEn\n",
            app_name_.c_str(), *(static_cast<int32_t *>(value)));
    if((*(static_cast<int32_t *>(value)))  >= 1){
        is_doldy_direct_decoding_enabled_ = true;
        ADK_LOG_DEBUG(LOGTAG " %s:%d Dolby direct decoding is enabled\n", __func__, __LINE__);
        dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR;
    } else {
        ADK_LOG_DEBUG(LOGTAG " Dolby direct decoding is not enabled\n");
        is_doldy_direct_decoding_enabled_ = false;
        spkr_mask_ = 1039;
        dolby_graph_ = GST_GRAPH_TYPE_IIDK;
    }
    ADK_LOG_DEBUG(LOGTAG " Relaunching the pipeline now for dolby direct decoding to come into effect\n");
    if(!RelaunchPipeline())
        ADK_LOG_ERROR(LOGTAG " %s:%d Unable to relaunch pipeline\n", __func__, __LINE__);
    else
        ADK_LOG_ERROR(LOGTAG " %s:%d Able to relaunch pipeline\n", __func__, __LINE__);

}

void MediaPlayerPrivate::GetIDECDolbyDirectDecodingEn(void *value, int *r){
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    ADK_LOG_INFO(LOGTAG  " The current value of DolbyDirectDecodingEn is %d\n",
        is_doldy_direct_decoding_enabled_);
    *(static_cast<int32_t *>(value)) = static_cast<int32_t>(is_doldy_direct_decoding_enabled_);
    return;
}

void MediaPlayerPrivate::GetMatTuningMode(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    ADK_LOG_INFO(LOGTAG  " The current value of MatTuningMode is %d\n",
         is_mat_tuning_mode_enabled);
    *(static_cast<int32_t *>(value)) = static_cast<int32_t>(is_mat_tuning_mode_enabled);
     return;
}

void MediaPlayerPrivate::SetMatTuningMode(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    if(*(static_cast<int32_t *>(value)) < 0) {
         ADK_LOG_ERROR(LOGTAG " Enter the value to either enable(>=1) or disable(0)\n");
         *r = -1;
         return ;
    }

    // set the tuning mode only when mat is running
    if (cur_codec_type_ == GST_CODEC_TYPE_MAT) {

        ADK_LOG_INFO("%s, " LOGTAG " value %d is set for property MatTuningMode\n",
                 app_name_.c_str(), *(static_cast<int32_t *>(value)));

        if (*(static_cast<int32_t *>(value)) >= 1) {
            is_mat_tuning_mode_enabled = true;
            dolby_graph_ = GST_GRAPH_TYPE_DOLBY_DEC_ONLY;
            ADK_LOG_DEBUG(LOGTAG " %s:%d Mat decoder tuning mode is enabled\n", __func__, __LINE__);
        } else {
            is_mat_tuning_mode_enabled = false;
            dolby_graph_ = GST_GRAPH_TYPE_IIDK;
            decode_only_ = false;
            ResetMatTuningModeConfigure();
        }
            if (!RelaunchPipeline())
                ADK_LOG_ERROR(LOGTAG " %s:%d Unable to relaunch pipeline\n", __func__, __LINE__);
            else
                ADK_LOG_ERROR(LOGTAG " %s:%d Able to relaunch pipeline\n", __func__, __LINE__);
    } else {
        ADK_LOG_WARNING(LOGTAG " Current codec type is not MAT, NOTE : tuning mode can be enabled only for MAT \n");
        *r = -1;
        return ;
    }
}

#endif
const char * MediaPlayerPrivate::codec_type_to_string(gst_codec_type_t codec_type) {
    switch (codec_type) {
#ifdef MELOD_DOLBY_PP_PLUGINS
        case GST_CODEC_TYPE_DDP:
            return "DDP";
        case GST_CODEC_TYPE_DD:
            return "DD";
        case GST_CODEC_TYPE_MAT:
            return "MAT";
        case GST_CODEC_TYPE_THD:
            return "THD";
        case GST_CODEC_TYPE_DTSX:
        case GST_CODEC_TYPE_DTS_CD:
            return "DTS";
#endif
        case GST_CODEC_TYPE_MP3:
            return "MP3";
        case GST_CODEC_TYPE_AAC:
            return "AAC";
        case GST_CODEC_TYPE_WMA:
            return "WMA";
        case GST_CODEC_TYPE_ALS:
            return "ALS";
        case GST_CODEC_TYPE_DSD:
            return "DSD";
        default:
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: Invalid codec type", __func__);
            ADK_LOG_INFO(LOGTAG " %s: Invalid codec type: %d", __func__, codec_type);
    }

    return NULL;
}

gboolean MediaPlayerPrivate::is_decoder_restart_valid(gst_codec_type_t codec_type, const char *decoder) {
    const char *codec_string = codec_type_to_string(codec_type);

    if (!g_strcmp0(decoder, codec_string)) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Restarting %s decoder", decoder);
        return TRUE;
    }
#ifdef MELOD_DOLBY_PP_PLUGINS
    if(codec_type == GST_CODEC_TYPE_MAT && (g_strcmp0(decoder, "THD") == 0)){
        return TRUE;
    }
#endif
    return FALSE;
}

void MediaPlayerPrivate::IDECDecRestart(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    std::string decoder = *static_cast<std::string *>(value);
    ADK_LOG_INFO("%s, " LOGTAG " %s: The decoder to restart is %s\n",
        app_name_.c_str(), __func__, decoder.c_str());

    if(cur_stream_type_ == GST_STREAM_TYPE_PCM){
        ADK_LOG_ERROR(LOGTAG " Current stream is PCM, No decoder is found to restart\n");
        *r = -1;
        return;
    }

    if(!is_decoder_restart_valid(cur_codec_type_, decoder.c_str())){
        ADK_LOG_ERROR(LOGTAG " Restart requested for invalid decoder\n");
        *r = -1;
        return ;
    }
    DeviceRemoved();
    if(!SetSource(player_info_)){
        ADK_LOG_ERROR(LOGTAG " Unable to restart decoder\n");
        *r = -1;
        return;
    }
    return;
}

void MediaPlayerPrivate::RestartOnAACStreamSwitch() {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    if(cur_stream_type_ !=GST_STREAM_TYPE_ENCODED) {
        ADK_LOG_ERROR(LOGTAG " %s, current stream type is not encoded, returning", __func__);
        return;
    }

    if(cur_codec_type_ != GST_CODEC_TYPE_AAC) {
        ADK_LOG_ERROR(LOGTAG " %s, current code type is not AAC, returning", __func__);
        return;
    }

    ADK_LOG_DEBUG(LOGTAG " %s, relaunching the pipeline", __func__);
    DeviceRemoved();
    if(!SetSource(player_info_)){
        ADK_LOG_ERROR(LOGTAG " %s, Unable to relaunch pipeline", __func__);
    }
    return;
}

void MediaPlayerPrivate::RegisterMessageSignalCallback(std::function<void(MediaPlayer::MessageSignal msg_signal, bool status, std::string detected_format)> onMessageSignalCb) {
    onMessageSignalCb_ = onMessageSignalCb;
}

void MediaPlayerPrivate::SendMessageSignal(MediaPlayer::MessageSignal msg_signal, bool status,
    std::string detected_format) {
    if (onMessageSignalCb_) {
        onMessageSignalCb_(msg_signal, status, detected_format);
    }
}

#ifdef DUALMONO_ENABLED
/* GetIDECDualMonoChannelMode:
 * Gets the DualMono property:
 * TRUE - if the current playback is Dual Mono, else FALSE - not a Dual Mono */
void MediaPlayerPrivate::GetIDECDualMonoChannelMode(void *value, int *r)
{
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    /* Used to represent the current channel selection mode*/
    int32_t channel_config = 0;
    switch (dual_mono_info_.dual_mono_channel_config_) {
        case DUAL_MONO_PLAY_STEREO:
            channel_config = 0;
            break;

        case DUAL_MONO_PLAY_LEFT:
            channel_config = 1;
            break;

        case DUAL_MONO_PLAY_RIGHT:
            channel_config = 2;
            break;
    }

    *(static_cast<int32_t *>(value)) = channel_config;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "channel_config detected is %d\n", channel_config);
    return;
}

/* SetIDECDualMonoChannelMode:
 * Function to handle the request for channel configuration selection
 * Below is the current supported channel configurations
 * If channel_config_play:
 * 0 ---> Play Stereo.
 * 1 ---> Play Left channel
 * 2 ---> Play Right channel
 * */
void MediaPlayerPrivate::SetIDECDualMonoChannelMode(void *value, int *r)
{
    GstPad *sinkpad = NULL;
    gchar *pad_name = NULL;
    gint64 end_time;
    GstElement *element = NULL;
    int32_t channel_config_play = *(static_cast<int32_t *>(value));

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s Entered channel_config_play: %d\n", __func__, channel_config_play);
    dual_mono_channel_config_t current_channel_config;
    switch (channel_config_play) {
        case 0:
            current_channel_config = DUAL_MONO_PLAY_STEREO;
            break;

        case 1:
            current_channel_config = DUAL_MONO_PLAY_LEFT;
            break;

        case 2:
            current_channel_config = DUAL_MONO_PLAY_RIGHT;
            break;

        default:
            GST_CAT_DEBUG(GST_CAT_DEFAULT,
                    "Unsupported input channel configuration : %d\n",
                    channel_config_play);
            *r = -1;
            return;
    }

    /* Check if same setting is requested again */
    if (current_channel_config == dual_mono_info_.dual_mono_channel_config_) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT,
                "requesting same input channel configuration : %d\n",
                channel_config_play);
        ADK_LOG_WARNING("%s requesting same input channel configuration : %d\n",
                __func__, channel_config_play);
        *r = -EINVAL;
        return;
    }

    /* Update cache values */
    dual_mono_info_.dual_mono_channel_config_ = current_channel_config;

    /* If current playback is with dual mono bin, then immediately apply latest channel config */
    if (TRUE == dual_mono_info_.is_current_stream_dual_mono) {
        update_dual_mono_bin(this);
    } else {
        ADK_LOG_WARNING("%s Not a dual mono stream", app_name_.c_str());
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exit %s\n", __func__);
    return;
}

/* Function: create_dual_mono_bin
 *
 * This function creates the Dual-Mono-Bin required for Dual Mono handling. */
gboolean MediaPlayerPrivate::create_dual_mono_bin (MediaPlayerPrivate *priv)
{
    GstPad *pad;
    GstCaps *caps = NULL;
    gboolean ret = TRUE;
    DualMonoInfo *comp_holder = &(priv->dual_mono_info_);

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    ADK_LOG_INFO("Entered %s\n", __func__);
    comp_holder->de_interleave = gst_element_factory_make("deinterleave", "de_interleave");
    g_assert(comp_holder->de_interleave);

    comp_holder->multi_queue = gst_element_factory_make("multiqueue", "multi_queue");
    g_assert(comp_holder->multi_queue);

    comp_holder->input_selector = gst_element_factory_make("input-selector", "input_selector");
    g_assert(comp_holder->input_selector);
    g_object_set(G_OBJECT(comp_holder->input_selector), "drop-backwards", TRUE, NULL);
    g_object_set(G_OBJECT(comp_holder->input_selector), "drop-same-alongwith-backwards", TRUE, NULL);

    comp_holder->audio_converter = gst_element_factory_make("audioconvert", "audio_converter");
    g_assert(comp_holder->audio_converter);

    comp_holder->audio_converter_filter = gst_element_factory_make("capsfilter",
            "audio_converter_filter");
    g_assert(comp_holder->audio_converter_filter);

    comp_holder->dualmonobin = gst_bin_new("Dual-Mono-Bin");
    g_assert(comp_holder->dualmonobin);

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "adding %" GST_PTR_FORMAT, comp_holder->de_interleave);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "adding %" GST_PTR_FORMAT, comp_holder->multi_queue);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "adding %" GST_PTR_FORMAT, comp_holder->input_selector);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "adding %" GST_PTR_FORMAT, comp_holder->audio_converter);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "adding %" GST_PTR_FORMAT, comp_holder->audio_converter_filter);
    gst_bin_add_many (GST_BIN (comp_holder->dualmonobin), comp_holder->de_interleave,
            comp_holder->multi_queue, comp_holder->input_selector,
            comp_holder->audio_converter, comp_holder->audio_converter_filter, NULL);

    /* Add callbacks for:
     * pad-added and no-more-pads signal for the De-Interleave element. */
    g_signal_connect (comp_holder->de_interleave, "pad-added",
            (GCallback) cb_deinter_pad_added, priv);
    g_signal_connect (comp_holder->de_interleave, "no-more-pads",
            (GCallback) cb_deinter_no_more_pads, priv);

    g_object_set(G_OBJECT(comp_holder->multi_queue), "max-size-buffers",
            GST_MAX_BUFFERS_SET_ON_MULTI_QUEUE, NULL );

    caps = gst_caps_new_simple ("audio/x-raw",
            "channels", G_TYPE_INT, GST_DUAL_MONO_CHANNEL_OUTPUT,
            NULL);
    g_assert(caps);
    g_object_set (G_OBJECT (comp_holder->audio_converter_filter), "caps", caps, NULL);

    /* ghost sink and src pads for dualmonobin */
    pad = gst_element_get_static_pad(comp_holder->de_interleave, "sink");
    gst_element_add_pad(comp_holder->dualmonobin, gst_ghost_pad_new("sink", pad));
    gst_object_unref(pad);
    pad = gst_element_get_static_pad(comp_holder->audio_converter_filter, "src");
    gst_element_add_pad(comp_holder->dualmonobin, gst_ghost_pad_new("src", pad));
    gst_object_unref(pad);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exit %s\n", __func__);
    ADK_LOG_INFO("exit %s\n", __func__);
    return ret;
}

/* update_dual_mono_bin:
 * Function to handle the actual channel configuration of dual mono
 * Below is the current supported channel configurations
 * If channel_config_play:
 * 0 ---> Play Stereo.
 * 1 ---> Play Left channel
 * 2 ---> Play Right channel
 * */
void MediaPlayerPrivate::update_dual_mono_bin (MediaPlayerPrivate *priv)
{
    GstPad *sinkpad = NULL;
    gchar *pad_name = NULL;
    gint64 end_time;
    GstElement *element = NULL;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    if (FALSE == priv->dual_mono_info_.is_current_stream_dual_mono) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Current pipeline do not have dual mono bin\n");
        return;
    }

    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: Request to play %d channels\n", __func__,
            priv->dual_mono_info_.dual_mono_channel_config_);
    ADK_LOG_INFO("%s: Request to play %d channels\n", __func__,
            priv->dual_mono_info_.dual_mono_channel_config_);
    switch (priv->dual_mono_info_.dual_mono_channel_config_) {
        case DUAL_MONO_PLAY_STEREO:
            element = gst_bin_get_by_name(GST_BIN(priv->pipeline_), "Dual-Mono-Bin");
            if (NULL != element) {
                gst_set_both_channel_playback(priv);
            }
            break;

        case DUAL_MONO_PLAY_LEFT:
        case DUAL_MONO_PLAY_RIGHT:
            element = gst_bin_get_by_name(GST_BIN(priv->pipeline_), "Dual-Mono-Bin");
            if (NULL == element) {
                g_mutex_lock (&(priv->dual_mono_info_.mutex));
                gst_set_single_channel_playback(priv);
                end_time = g_get_monotonic_time () + GST_DUAL_MONO_WAIT_TIME;
                if (!g_cond_wait_until(&(priv->dual_mono_info_.cond),
                            &(priv->dual_mono_info_.mutex), end_time)) {
                    /* timeout has occured */
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Condition Timed Out\n");
                    ADK_LOG_INFO("%s Condition Timed Out\n", __func__);
                }
                else {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Received the signal\n");
                    ADK_LOG_INFO("%s Received the signal\n", __func__);
                }
                g_mutex_unlock(&(priv->dual_mono_info_.mutex));
            }

            if (NULL != priv->dual_mono_info_.input_selector) {
                /* The input-selector element has pads name starting with:
                 * sink_0, sink_1 and so on.
                 * Hence the "channel_config_play - 1" below */
                pad_name = g_strdup_printf("sink_%u",
                    (priv->dual_mono_info_.dual_mono_channel_config_ - 1));
                ADK_LOG_INFO("%s input selector for pad name %s\n", __func__, pad_name);
                sinkpad = gst_element_get_static_pad(priv->dual_mono_info_.input_selector, pad_name);
                g_free(pad_name);
                g_object_set(G_OBJECT (priv->dual_mono_info_.input_selector), "active-pad", sinkpad,
                        NULL);
            }
            break;

        default:
            GST_CAT_DEBUG(GST_CAT_DEFAULT,
                    "Unsupported input channel configuration : %d\n",
                    priv->dual_mono_info_.dual_mono_channel_config_);
            break;
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exit %s\n", __func__);
    ADK_LOG_INFO("Exit %s\n", __func__);
    return;
}

/* cb_deinter_pad_added:
 * Called when deinterleave adds a new src pad */
void MediaPlayerPrivate::cb_deinter_pad_added(
    GstElement *element, GstPad *pad G_GNUC_UNUSED, gpointer user_data) {
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    ADK_LOG_INFO("Entered %s\n", __func__);
    MediaPlayerPrivate *priv = (MediaPlayerPrivate *)user_data;
    g_assert(priv);
    g_mutex_lock(&(priv->dual_mono_info_.mutex_de_interleave));
    /* Linking deinterleave-->multiqueue-->input-selector elements */
    gst_element_link(element, priv->dual_mono_info_.multi_queue);
    gst_element_link(priv->dual_mono_info_.multi_queue, priv->dual_mono_info_.input_selector);
    gst_element_set_state(priv->dual_mono_info_.multi_queue, GST_STATE_PLAYING);
    gst_element_set_state(priv->dual_mono_info_.input_selector, GST_STATE_PLAYING);
    /* TODO:
     * This should be added as a notify::active-pad signal for input-selector */
    priv->gst_activate_input_selector(priv);
    g_mutex_unlock(&(priv->dual_mono_info_.mutex_de_interleave));
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exit %s\n", __func__);
    ADK_LOG_INFO("Exit %s\n", __func__);
}

/* cb_deinter_no_more_pads:
 * Called when deinterleave has done with adding of the src pads */
void MediaPlayerPrivate::cb_deinter_no_more_pads (GstElement *element, gpointer user_data)
{
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    ADK_LOG_INFO("Entered %s\n", __func__);
    MediaPlayerPrivate *priv = (MediaPlayerPrivate *)user_data;
    GST_DEBUG_OBJECT(element, "pad-added for element %s\n",
            GST_ELEMENT_NAME(element));
    g_assert(priv);
    g_mutex_lock(&(priv->dual_mono_info_.mutex_de_interleave));
    /* Signalling that all the src pads were created for deinterleave element */
    g_cond_signal(&(priv->dual_mono_info_.cond));
    g_mutex_unlock(&(priv->dual_mono_info_.mutex_de_interleave));
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exit %s\n", __func__);
    ADK_LOG_INFO("Exit %s\n", __func__);
}

/* gst_activate_input_selector:
 * Activating the input-selector's src pad and connect the required elements */
void MediaPlayerPrivate::gst_activate_input_selector (MediaPlayerPrivate *priv)
{
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    GstPad *src_pad = NULL;
    if (NULL == priv) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Dual mono is not available\n");
        g_assert(priv);
    }

    src_pad = gst_element_get_static_pad(priv->dual_mono_info_.input_selector, "src");
    if (!gst_pad_is_active(src_pad)) {
        /* making the src pad active if it is not active */
        (void) gst_pad_set_active(src_pad, TRUE);
    }
    if (GST_PAD_IS_LINKED(src_pad)) {
        GST_CAT_DEBUG(GST_CAT_DEFAULT, "Input-selector is already linked\n");
        gst_object_unref(src_pad);
        return;
    }
    /* Linking input-selector-->audioconvert-->capsfilter(audio_conv_filter) */
    gst_element_link_many(priv->dual_mono_info_.input_selector,
        priv->dual_mono_info_.audio_converter, priv->dual_mono_info_.audio_converter_filter, NULL);
    gst_element_set_state(priv->dual_mono_info_.audio_converter, GST_STATE_PLAYING);
    gst_element_set_state(priv->dual_mono_info_.audio_converter_filter, GST_STATE_PLAYING);
    gst_element_set_state(priv->dual_mono_info_.dualmonobin, GST_STATE_PLAYING);
    gst_object_unref(src_pad);
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exit %s\n", __func__);
    return;
}

/* cb_ignore_eos:
 * This callback is used to send the data packets that is present in the Dual
 * Mono Bin before removing the Dual-Mono-Bin in case both_the channel data
 * has to be played */
GstPadProbeReturn MediaPlayerPrivate::cb_ignore_eos (GstPad *pad G_GNUC_UNUSED, GstPadProbeInfo *info,
        gpointer user_data)
{
    MediaPlayerPrivate *priv = (MediaPlayerPrivate *)user_data;
    GstEvent *event = NULL;

    if (priv == NULL)
        return GST_PAD_PROBE_REMOVE;

    if (priv->pipeline_ == NULL)
        return GST_PAD_PROBE_REMOVE;

    event = gst_pad_probe_info_get_event(info);
    if (GST_EVENT_TYPE (event) != GST_EVENT_EOS) {
        return GST_PAD_PROBE_PASS;
    }
    /* Signalling that the EOS is out and will be dropped. */
    g_cond_signal(&(priv->dual_mono_info_.cond));
    return GST_PAD_PROBE_DROP;
}

/* cb_single_channel_playback:
 * This performs the single channel selection and playback in case of a Dual
 * Mono Stream playback */
GstPadProbeReturn MediaPlayerPrivate::cb_single_channel_playback (
    GstPad *pad, GstPadProbeInfo *info G_GNUC_UNUSED, gpointer user_data) {
    MediaPlayerPrivate *priv = (MediaPlayerPrivate *)user_data;
    GstElement *element = NULL;
    GstElement *decbin = NULL;
    GstCaps *caps = NULL;
    gchar *name = NULL;
    GstStateChangeReturn state;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s\n", __func__);
    ADK_LOG_INFO("Entered %s\n", __func__);
    if (NULL == priv)
        return GST_PAD_PROBE_REMOVE;

    decbin = gst_pad_get_parent_element(pad);
    element = gst_bin_get_by_name(GST_BIN(priv->pipeline_), "Dual-Mono-Bin");
    if ((NULL == element) && (NULL != decbin)) {
        GstPad *pad1 = NULL;
        gchar *pad_name;

        pad_name = gst_pad_get_name(pad);

        /* get the peer linked pad */
        pad1 = gst_pad_get_peer(pad);
        g_assert(pad1);

        /* Get the peer element after decodebin */
        element = gst_pad_get_parent_element(pad1);
        g_assert(element);
        g_object_get(G_OBJECT(element), "name", &name, NULL);
        std::unique_ptr<const gchar, gcharFree> ele_ptr {name};
        /* Get the caps of the peer element of decodebin */
        caps = gst_pad_get_current_caps(pad1);
        gst_element_unlink_pads(decbin, pad_name, element, "sink");
        gst_object_unref (pad1);

        /* create dual_mono_bin */
        if (TRUE == priv->create_dual_mono_bin(priv)) {
            if (!gst_bin_add(GST_BIN(priv->pipeline_), priv->dual_mono_info_.dualmonobin)) {
                GST_CAT_ERROR(GST_CAT_DEFAULT, "couldn't add dualmono-bin to pipeline");
                ADK_LOG_ERROR(LOGTAG "couldn't add dualmono-bin to pipeline");
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex",
                    __func__);
                priv->pipeline_mutex_.unlock();
                return GST_PAD_PROBE_DROP;
            } else {
                ADK_LOG_INFO(LOGTAG "%s: added dualmono-bin to pipeline", __func__);
            }
            ADK_LOG_INFO(LOGTAG "%s: sink pad available for Dual mono bin", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: "
                "sink pad available for Dual mono bin", __func__);
            if (!gst_element_link_pads(decbin, pad_name,
                priv->dual_mono_info_.dualmonobin, "sink")) {
                GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: Could not link "
                    "decodebin and dualmonobin", __func__);
                ADK_LOG_ERROR(LOGTAG "%s: Could not link decodebin and dualmonobin", __func__);
                ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                priv->pipeline_mutex_.unlock();
                return GST_PAD_PROBE_DROP;
            }
            if(priv->is_dap_enabled_){
                ADK_LOG_INFO(LOGTAG "%s: DAP is enabled for dualmono", __func__);
                if((priv->dualmono_dap_audioconvert_ == NULL) &&
                    (priv->dualmono_dap_filter_ == NULL)){
                    /* factory make the audioconvert and capsfilter only once */
                    priv->dualmono_dap_audioconvert_ = gst_element_factory_make("audioconvert",
                        adk::mediaplayerlib::kDualmonoDapAudioconvert);
                    priv->dualmono_dap_filter_ = gst_element_factory_make("capsfilter",
                        adk::mediaplayerlib::kDualmonoDapFilter);
                }
                if((NULL == gst_bin_get_by_name(GST_BIN(priv->pipeline_),
                    adk::mediaplayerlib::kDualmonoDapAudioconvert)) &&
                    (NULL == gst_bin_get_by_name(GST_BIN(priv->pipeline_),
                    adk::mediaplayerlib::kDualmonoDapFilter))) {
                    ADK_LOG_INFO(LOGTAG "%s: adding audioconvert and capsfilter to support"
                        "dual-mono + dap single channel playback", __func__);
                    if (!gst_bin_add(GST_BIN(priv->pipeline_), priv->dualmono_dap_audioconvert_)) {
                        GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: "
                            "couldn't add dualmono_dap_audioconvert to pipeline", __func__);
                        ADK_LOG_ERROR(LOGTAG "couldn't add dualmono_dap_audioconvert to pipeline");
                        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                        priv->pipeline_mutex_.unlock();
                        return GST_PAD_PROBE_DROP;
                    } else {
                        ADK_LOG_INFO(LOGTAG "%s: "
                            "added dualmono_dap_audioconvert to pipeline", __func__);
                    }
                    if (!gst_bin_add(GST_BIN(priv->pipeline_), priv->dualmono_dap_filter_)) {
                        GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: couldn't add "
                            "dualmono_dap_filter to pipeline", __func__);
                        ADK_LOG_ERROR(LOGTAG "%s: "
                            "couldn't add dualmono_dap_filter to pipeline", __func__);
                        ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                        GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                        priv->pipeline_mutex_.unlock();
                        return GST_PAD_PROBE_DROP;
                    } else {
                        ADK_LOG_INFO(LOGTAG "%s: added dualmono_dap_filter to pipeline",
                            __func__);
                    }
                }
                g_object_set(G_OBJECT(priv->dualmono_dap_audioconvert_), "caps", caps, NULL);
                if (!gst_element_link_many(priv->dual_mono_info_.dualmonobin,
                    priv->dualmono_dap_audioconvert_, priv->dualmono_dap_filter_, element, NULL)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: Could not link dualmonobin -> "
                        "dualmono_dap_audioconvert -> dualmono_dap_filter -> %s", __func__, name);
                    ADK_LOG_ERROR(LOGTAG "%s: Could not link dualmonobin -> "
                        "dualmono_dap_audioconvert -> dualmono_dap_filter -> %s", __func__, name);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                state = gst_element_set_state(GST_ELEMENT(priv->dual_mono_info_.dualmonobin),
                    GST_STATE_PLAYING);
                if (state == GST_STATE_CHANGE_FAILURE) {
                    ADK_LOG_ERROR(LOGTAG " %s: Dualmonobin setting to playing state failed",
                        __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                state = gst_element_set_state(GST_ELEMENT(priv->dualmono_dap_audioconvert_),
                    GST_STATE_PLAYING);
                if (state == GST_STATE_CHANGE_FAILURE) {
                    ADK_LOG_ERROR(LOGTAG " %s: dualmono_dap_audioconvert setting "
                        "to playing state failed", __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                state = gst_element_set_state(GST_ELEMENT(priv->dualmono_dap_filter_),
                    GST_STATE_PLAYING);
                if (state == GST_STATE_CHANGE_FAILURE) {
                    ADK_LOG_ERROR(LOGTAG "%s: dualmono_dap_filter setting "
                        "to playing state failed", __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
            } else {
                ADK_LOG_INFO(LOGTAG "%s: DAP is not enabled for dualmono", __func__);
                if (!gst_element_link_many(priv->dual_mono_info_.dualmonobin, element, NULL)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: Could not link dualmonobin -> %s",
                        __func__, name);
                    ADK_LOG_ERROR(LOGTAG "%s: Could not link dualmonobin -> %s", __func__, name);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                state = gst_element_set_state(GST_ELEMENT(priv->dual_mono_info_.dualmonobin),
                    GST_STATE_PLAYING);
                if (state == GST_STATE_CHANGE_FAILURE) {
                    ADK_LOG_ERROR(LOGTAG "%s: Dualmonobin setting to playing state failed",
                        __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
            }
        }
        g_free(pad_name);
        gst_object_unref (element);
        gst_object_unref (decbin);
        gst_caps_unref(caps);
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exited %s\n", __func__);
    ADK_LOG_INFO("Exit %s\n", __func__);
    return GST_PAD_PROBE_REMOVE;
}

/* cb_play_both_channel_data:
 * This performs the stereo channel playback in case of a Dual
 * Mono Stream playback */
GstPadProbeReturn MediaPlayerPrivate::cb_play_both_channel_data (
    GstPad *pad, GstPadProbeInfo *info G_GNUC_UNUSED, gpointer user_data) {
    MediaPlayerPrivate *priv = (MediaPlayerPrivate *)user_data;

    GstElement *decbin = NULL;
    gchar *name = NULL;
    GstStateChangeReturn state;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s", __func__);
    ADK_LOG_INFO("Entered %s", __func__);

    if (priv == NULL)
        return GST_PAD_PROBE_REMOVE;

    g_mutex_lock (&(priv->dual_mono_info_.mutex));
    decbin = gst_pad_get_parent_element(pad);
    if ((NULL != priv->dual_mono_info_.dualmonobin) && (NULL != decbin)) {
        GstPad *srcpad, *sinkpad;
        gint64 end_time;
        GstElement *downstream_element = NULL;
        GstPad *pad1 = NULL;
        GstPad *pad2 = NULL;
        gchar *pad_name;

        pad_name = gst_pad_get_name(pad);
        /* install probe for EOS */
        srcpad = gst_element_get_static_pad(priv->dual_mono_info_.dualmonobin, "src");
        gst_pad_add_probe(srcpad, GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM,
                cb_ignore_eos, priv, NULL);
        gst_object_unref(srcpad);
        /* push EOS into the dual mono bin */
        sinkpad = gst_element_get_static_pad(priv->dual_mono_info_.dualmonobin, "sink");
        gst_pad_send_event(sinkpad, gst_event_new_eos ());
        end_time = g_get_monotonic_time() + GST_DUAL_MONO_WAIT_TIME;
        if (!g_cond_wait_until(&(priv->dual_mono_info_.cond),
                    &(priv->dual_mono_info_.mutex), end_time)) {
            /* timeout has passed */
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Condition Timed Out");
            ADK_LOG_INFO("%s Condition Timed Out", __func__);
        } else {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "Received the signal");
            ADK_LOG_INFO("%s Received the signal", __func__);
        }
        gst_object_unref (sinkpad);
        pad1 = gst_element_get_static_pad(priv->dual_mono_info_.dualmonobin, "src");
        /* get the peer linked pad */
        pad2 = gst_pad_get_peer(pad1);
        /* Get the peer element after decodebin */
        downstream_element = gst_pad_get_parent_element(pad2);
        gst_element_unlink_pads(decbin, pad_name, priv->dual_mono_info_.dualmonobin, "sink");
        gst_element_unlink_many(priv->dual_mono_info_.dualmonobin, downstream_element, NULL);
        if(priv->is_dap_enabled_){
            /* removing the audioconvert and capsfilter added to support
             * dual-mono + dap single channel playback */
            if(gst_bin_get_by_name(GST_BIN(priv->pipeline_),
                adk::mediaplayerlib::kDualmonoDapAudioconvert)){
                state = gst_element_set_state(priv->dualmono_dap_audioconvert_, GST_STATE_NULL);
                if (state == GST_STATE_CHANGE_FAILURE) {
                    ADK_LOG_ERROR(LOGTAG "%s:"
                        " dualmono_dap_audioconvert setting to NULL state failed", __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                if (!gst_bin_remove(GST_BIN(priv->pipeline_), priv->dualmono_dap_audioconvert_)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT,
                        "%s: couldn't remove dualmono_dap_audioconvert", __func__);
                    ADK_LOG_ERROR("%s couldn't remove dualmono_dap_audioconvert", __func__);
                } else {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: removed dualmono_dap_audioconvert",
                        __func__);
                    ADK_LOG_INFO("%s removed dualmono_dap_audioconvert", __func__);
                }
            }
            pad1 = gst_element_get_static_pad(priv->dualmono_dap_filter_, "src");
            pad2 = gst_pad_get_peer(pad1);
            downstream_element = gst_pad_get_parent_element(pad2);
            if (gst_bin_get_by_name(GST_BIN(priv->pipeline_),
                    adk::mediaplayerlib::kDualmonoDapFilter)) {
                state = gst_element_set_state(priv->dualmono_dap_filter_, GST_STATE_NULL);
                if (state == GST_STATE_CHANGE_FAILURE) {
                    ADK_LOG_ERROR(LOGTAG "%s:"
                        " dualmono_dap_filter setting to NULL state failed", __func__);
                    ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
                    priv->pipeline_mutex_.unlock();
                    return GST_PAD_PROBE_DROP;
                }
                if (!gst_bin_remove(GST_BIN(priv->pipeline_), priv->dualmono_dap_filter_)) {
                    GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: couldn't remove dualmono_dap_filter",
                        __func__);
                    ADK_LOG_ERROR("%s couldn't remove dualmono_dap_filter", __func__);
                } else {
                    GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: removed dualmono_dap_filter", __func__);
                    ADK_LOG_INFO("%s removed dualmono_dap_filter", __func__);
                }
            }
        }
        gst_element_send_event(priv->dual_mono_info_.dualmonobin, gst_event_new_flush_start());
        gst_element_send_event(priv->dual_mono_info_.dualmonobin, gst_event_new_flush_stop(-1));
        state =
            gst_element_set_state (priv->dual_mono_info_.dualmonobin, GST_STATE_NULL);
        if (state == GST_STATE_CHANGE_FAILURE) {
            ADK_LOG_ERROR(LOGTAG "%s: Dualmonobin setting to NULL state failed", __func__);
            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
            priv->pipeline_mutex_.unlock();
            return GST_PAD_PROBE_DROP;
        }

        if (!gst_bin_remove(GST_BIN (priv->pipeline_), priv->dual_mono_info_.dualmonobin)) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: couldn't remove dualmono-bin", __func__);
            ADK_LOG_ERROR("%s couldn't remove dualmono-bin", __func__);
        } else {
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: removed dualmono-bin from pipeline", __func__);
            ADK_LOG_INFO("%s removed dualmono-bin from pipeline", __func__);
        }

        g_object_get(G_OBJECT(downstream_element), "name", &name, NULL);
        std::unique_ptr<const gchar, gcharFree> ele_ptr {name};
        /* Link decoderbin and the next element (identity_sink/pp-bin)*/
        if (!gst_element_link_pads(decbin, pad_name, downstream_element, "sink")) {
            GST_CAT_ERROR(GST_CAT_DEFAULT, "%s: Could not link decodebin and %s",
                __func__, name);
            ADK_LOG_ERROR(LOGTAG "%s: Could not link decodebin and %s", __func__, name);
            ADK_LOG_INFO(LOGTAG "%s: unlocking pipeline mutex", __func__);
            GST_CAT_DEBUG(GST_CAT_DEFAULT, "%s: unlocking pipeline mutex", __func__);
            priv->pipeline_mutex_.unlock();
            return GST_PAD_PROBE_DROP;
        }
        gst_element_sync_state_with_parent(decbin);
        gst_element_sync_state_with_parent(downstream_element);
        gst_object_unref(downstream_element);
        gst_object_unref(pad1);
        gst_object_unref(pad2);
        g_free(pad_name);
    }
    if (decbin) {
        gst_object_unref(decbin);
    }
    g_mutex_unlock(&(priv->dual_mono_info_.mutex));
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exited %s", __func__);
    ADK_LOG_INFO("Exited %s", __func__);
    return GST_PAD_PROBE_REMOVE;
}

/* gst_set_single_channel_playback:
 * Function that installs a probe callback to perform single channel selection
 * and playback in case of a Dual Mono stream */
void MediaPlayerPrivate::gst_set_single_channel_playback (MediaPlayerPrivate *priv) {
    gulong probe;
    GstElement *element = NULL;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s", __func__);
    ADK_LOG_INFO("Entered %s", __func__);
    element = gst_bin_get_by_name(GST_BIN((priv->pipeline_)), "decodebin");
    if (NULL != element) {
        /* We need to handle the below in case the pipeline formation
         * changes from decodebin to element based approach.
         * We have to look for the appropriate pad name */
        GST_DEBUG_OBJECT(priv->pipeline_, "decbin_pad_name %s",
                priv->dual_mono_info_.decbin_pad_name);
        ADK_LOG_DEBUG(LOGTAG "decbin_pad_name %s",
                priv->dual_mono_info_.decbin_pad_name);
        GstPad *pad = gst_element_get_static_pad(GST_ELEMENT_CAST (element),
                priv->dual_mono_info_.decbin_pad_name);
        probe = gst_pad_add_probe(pad, (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK_DOWNSTREAM |
                    GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_IDLE),
                (GstPadProbeCallback) cb_single_channel_playback, priv,
                NULL);
        (void) probe;
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exited %s", __func__);
    ADK_LOG_INFO("Exit %s", __func__);
    return;
}

/* gst_set_both_channel_playback:
 * Function that installs a probe callback to perform stereo channel playback
 * in case of a Dual Mono stream */
void MediaPlayerPrivate::gst_set_both_channel_playback(MediaPlayerPrivate *priv) {
    gulong probe;
    GstElement *element = NULL;
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Entered %s", __func__);
    ADK_LOG_INFO("Entered %s\n", __func__);
    element = gst_bin_get_by_name(GST_BIN(priv->pipeline_), "decodebin");
    if (NULL != element) {
        GstPad *pad = gst_element_get_static_pad(GST_ELEMENT_CAST (element),
                priv->dual_mono_info_.decbin_pad_name);
        probe = gst_pad_add_probe(pad, (GstPadProbeType)(GST_PAD_PROBE_TYPE_BLOCK_DOWNSTREAM |
                    GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_IDLE),
                (GstPadProbeCallback) cb_play_both_channel_data, priv, NULL);
        (void) probe;
    }
    GST_CAT_DEBUG(GST_CAT_DEFAULT, "Exited %s", __func__);
    ADK_LOG_INFO("Exit %s\n", __func__);
    return;
}
#endif /* DUALMONO_ENABLED */

void MediaPlayerPrivate::GetDapSpeakerPresenceMask(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);
    *(static_cast<uint64_t *>(value)) = dap_props.static_params.updated_speakers;
}

void MediaPlayerPrivate::GetDapVirtualizerProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    virtualizer_t *virtualizer = NULL;
    g_object_get(G_OBJECT(dap_), "virtualizer", &virtualizer, NULL);
    if (!virtualizer) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve virtualizer gst property of dap", __func__);
        *r =-1;
    } else {
        if (property == "FrontSpeakerAngle") {
            *(static_cast<uint32_t *>(value)) = virtualizer->virtualizer_front_speaker_angle;
        } else if (property == "SurroundSpeakerAngle") {
            *(static_cast<uint32_t *>(value)) = virtualizer->virtualizer_surround_speaker_angle;
        } else if (property == "RearSurroundSpeaker") {
            *(static_cast<uint32_t *>(value)) =
                virtualizer->virtualizer_rear_surround_speaker_angle;
        } else if (property == "HeightSpeakerAngle") {
            *(static_cast<uint32_t *>(value)) = virtualizer->virtualizer_height_speaker_angle;
        } else if (property == "RearHeightSpeakerAngle") {
            *(static_cast<uint32_t *>(value)) = virtualizer->virtualizer_rear_height_speaker_angle;
        }
    }
}

bool get_dap_height_filter_enabled (const uint64_t speakers, const int virtualization_enabled,
    const int height_filter_mode)
{
    if (height_filter_mode != QAP_DAP_CPDP_HEIGHT_FILTER_DISABLED) {
        if (height_filter_mode == QAP_DAP_CPDP_HEIGHT_FILTER_UP_FIRING && (speakers & AR_SPEAKER_HEIGHTS_MASK))
            return true;
        else if (height_filter_mode == QAP_DAP_CPDP_HEIGHT_FILTER_FRONT_FIRING && virtualization_enabled)
            return true;
    }
    return false;
}

void MediaPlayerPrivate::GetDapHeightFilterEn(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    gint32 value_gint32;
    g_object_get(G_OBJECT(dap_), "height-filter", &value_gint32, NULL);
    *(static_cast<bool *>(value)) = get_dap_height_filter_enabled(dap_props.static_params.speakers,
                                        dap_props.static_params.virt_mode,
                                        static_cast<int32_t>(value_gint32));
}

void MediaPlayerPrivate::GetDapVolumeLevelerProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    volume_leveler_t *vol = NULL;
    g_object_get(G_OBJECT(dap_), "volume-leveler", &vol, NULL);
    if (!vol) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve volume-leveler gst property of dap", __func__);
        *r = -1;
    } else {
        if (property == "VolLevelerEnable") {
            *(static_cast<bool *>(value)) = vol->volume_leveler_enable;
        } else if (property == "VolLevelerAmount") {
            *(static_cast<int32_t *>(value)) = vol->volume_leveler_amount;
        } else if (property == "VolLevelerInTarget") {
            *(static_cast<int32_t *>(value)) = vol->volume_leveler_in_target;
        } else if (property == "VolLevelerOutTarget") {
            *(static_cast<int32_t *>(value)) = vol->volume_leveler_out_target;
        }
    }
}

void MediaPlayerPrivate::GetDapVmcal(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG " %s", app_name_.c_str(), __func__);

    gint32 value_gint32;
    g_object_get(G_OBJECT(dap_), "volume-modeler-calibration", &value_gint32, NULL);
    *(static_cast<int32_t *>(value)) =
        value_gint32/(1 << QAP_DAP_CPDP_VOLUME_MODELER_CALIBRATION_FRAC_BITS);
}

void MediaPlayerPrivate::GetDapIntelligentEquilizerProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG "%s", app_name_.c_str(), __func__);

    intelligent_equalizer_t *ineq = NULL;
    g_object_get(G_OBJECT(dap_), "intelligent-equilizer", &ineq, NULL);
    if (!ineq) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve intelligent-equilizer gst property of dap",
            __func__);
        *r = -1;
    } else {
        if (property == "IntelligentEqEnable") {
            *(static_cast<int32_t *>(value)) = ineq->ieq_en;
        } else if (property == "IntelligentEqAmount") {
            *(static_cast<int32_t *>(value)) = ineq->ieq_set;
        }
    }
}

void MediaPlayerPrivate::GetDapDialogEnhancerProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG "%s", app_name_.c_str(), __func__);

    dialog_enhancer_t *dia = NULL;
    g_object_get(G_OBJECT(dap_), "dialog-enhancer", &dia, NULL);
    if (!dia) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve dialog-enhancer gst property of dap",
            __func__);
        *r=-1;
    } else {
        if (property == "DialogueEnhancerEnable") {
            *(static_cast<bool *>(value)) = dia->dialog_enhancer_enable;
        } else if (property == "DialogueEnhancerAmount") {
            *(static_cast<int32_t *>(value)) = dia->dialog_enhance_amt;
        } else if (property == "DialogueEnhancerDucking") {
            *(static_cast<int32_t *>(value)) = dia->dialog_enhance_ducking_amt;
        }
    }
}

void MediaPlayerPrivate::GetDapMediaIntelligenceProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG "%s", app_name_.c_str(), __func__);

    media_intelligence_t *media = NULL;
    g_object_get(G_OBJECT(dap_), "media-intelligence", &media, NULL);
    if (!media) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve media-intelligence gst property of dap",
            __func__);
        *r = -1;
    } else {
        if (property == "DialogEnhancerEnable") {
            *(static_cast<int32_t *>(value)) = media->mi_dialog_enhancer_en;
        } else if (property == "MiVolLevelerEnable") {
            *(static_cast<int32_t *>(value)) = media->mi_vol_leveler_en;
        } else if (property == "IntEqEnable") {
            *(static_cast<int32_t *>(value)) = media->mi_ieq_en;
        } else if (property == "SurroundCompressorEnable") {
            *(static_cast<int32_t *>(value)) = media->mi_surround_boost_en;
        }
    }
}

void MediaPlayerPrivate::GetDapBassEnhancerProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG "%s", app_name_.c_str(), __func__);

    bass_enhancer_t *bass = NULL;
    g_object_get(G_OBJECT(dap_), "bass-enhancer", &bass, NULL);
    if (!bass) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve bass-enhancer gst property of dap", __func__);
        *r = -1;
    } else {
        if (property == "BassEnhancementEnable") {
            *(static_cast<bool *>(value)) = bass->bass_enhancer_enable;
        } else if (property == "BassEnhancementBoost") {
            *(static_cast<int32_t *>(value)) = bass->bass_enhancer_boost_set;
        } else if (property == "BassEnhancementCutoffFreq") {
            *(static_cast<uint32_t *>(value)) = bass->bass_enhancer_cutoff_freq;
        } else if (property == "BassEnhancementWidth") {
            *(static_cast<int32_t *>(value)) = bass->bass_enhancer_width_set;
        }
    }
}

void MediaPlayerPrivate::GetDapAudioRegulatorProp(std::string property, void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG "%s", app_name_.c_str(), __func__);

    audio_regulator_t *reg = NULL;
    g_object_get(G_OBJECT(dap_), "audio-regulator", &reg, NULL);
    if (!reg) {
        ADK_LOG_ERROR(LOGTAG "%s, could not retrieve audio-regulator gst property of dap",
            __func__);
        *r=-1;
    } else {
        if (property == "AudioRegulatorEnable") {
            *(static_cast<int32_t *>(value)) = reg->regulator_enable;
        } else if (property == "RegulatorSpeakerDistortionEnable") {
            *(static_cast<int32_t *>(value)) = reg->regulator_speaker_dist_enable;
        } else if (property == "RegulatorRelaxationAmount") {
            *(static_cast<int32_t *>(value)) = reg->regulator_relaxation_amount;
        } else if (property == "RegulatorTimbrePreservation") {
            *(static_cast<int32_t *>(value)) = reg->regulator_timbre_preservation;
        }
    }
}

void MediaPlayerPrivate::GetDapVlampEnProp(void *value, int *r) {
    ADK_LOG_INFO("%s, " LOGTAG "%s", app_name_.c_str(), __func__);
    *(static_cast<int32_t *>(value)) = dap_props.dynamic_params.b_vlamp;
}

}  // namespace adk
