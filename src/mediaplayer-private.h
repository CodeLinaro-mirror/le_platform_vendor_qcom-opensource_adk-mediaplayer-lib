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

#ifndef _MEDIAPLAYERPRIVATE__H
#define _MEDIAPLAYERPRIVATE__H

#include <glib-unix.h>
#include <gst/app/gstappsrc.h>
#include <gst/audio/audio-channels.h>
#include <gst/gst.h>
#include <stdint.h>
#include <semaphore.h>
#include <unistd.h>
#include <iostream>


#ifdef BASEMACHINE_qcs40x
#include <systemdq/sd-bus.h>
#endif

#ifdef BASEMACHINE_IPQx
#include <gio/gio.h>
#include <glib-unix.h>
#include <glib.h>
#endif

#include <adk/config/config.h>
#include <adk/mediaplayer.h>
#ifdef MELOD_DOLBY_PP_PLUGINS
#include <dolby_dap.h>
#include <melod/bass_management_calibration_api.h>
#include <melod/meloD_matrix_calibration_api.h>
#include <melod/meloD_multiband_drc_calibration_api.h>
#include <melod/melod_around_calibration_api.h>
#endif

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <functional>
#include <iterator>
#include <mutex>
#include <sstream>
#include <stack>
#include <thread>
#include <unordered_map>

#include "adk/log.h"
#include "mediaplayer-strings.h"
#define LOGTAG "MEDIAPLAYER_PRIVATE"

#define PA_MAX_CHANNEL_POSITION 25
#define MPRIS_NAME "org.mpris.MediaPlayer2"
#define MPRIS_PLAYER_NAME_POS_START 23
GST_DEBUG_CATEGORY_EXTERN(mediaplayerlib_debug);
#define GST_CAT_DEFAULT mediaplayerlib_debug

#ifdef PP_CONFIG_ENABLED
#include <list>
template <char... Args>
struct dbus_type_to_str {
    static constexpr const char value[] = {Args..., '\0'};
};
template <char... Args>
constexpr const char dbus_type_to_str<Args...>::value[];
#endif /* PP_CONFIG_ENABLED */

#ifdef DUALMONO_ENABLED
/* Specifies the maximum number of frames that can be buffered in the
 * Multiqueue element */
#define GST_MAX_BUFFERS_SET_ON_MULTI_QUEUE 5
/* Specifies the number of channels of output for a Dual Mono Stream */
#define GST_DUAL_MONO_CHANNEL_OUTPUT 2
#define GST_DUAL_MONO_WAIT_TIME (2 * GST_SECOND)
/* Specifies the channel count for which the Dual Mono Feature is supported */
#define DUAL_MONO_CHANNEL_CONF_SUPPORT 2
#endif /* DUALMONO_ENABLED */

typedef enum {
    GST_GRAPH_TYPE_IIDK,
    GST_GRAPH_TYPE_DOLBY_DEC_DAP,
    GST_GRAPH_TYPE_DOLBY_DEC_ONLY,
    GST_GRAPH_TYPE_DOLBY_DEC_OAR_DAP, /*regular graph */
    GST_GRAPH_TYPE_DOLBY_DEC_DAP_OAR,  /*extended graph */
    GST_GRAPH_TYPE_DAP_ONLY,
    GST_GRAPH_TYPE_DAP_OAR,
} gst_dolby_graph_type_t;

typedef enum {
    GST_GRAPH_TYPE_DTSX_ONLY,
    GST_GRAPH_TYPE_DTSX_VIRTUALX
} gst_dts_graph_type_t;

typedef enum {
    GST_CODEC_TYPE_DDP,
    GST_CODEC_TYPE_DD,
    GST_CODEC_TYPE_MAT,
    GST_CODEC_TYPE_THD,
    GST_CODEC_TYPE_DTSX,
    GST_CODEC_TYPE_DTS_CD,
    GST_CODEC_TYPE_MP3,
    GST_CODEC_TYPE_AAC,
    GST_CODEC_TYPE_WMA,
    GST_CODEC_TYPE_ALS,
    GST_CODEC_TYPE_DSD,
    GST_CODEC_TYPE_UNKNOWN
} gst_codec_type_t;

typedef enum {
    GST_STREAM_TYPE_PCM,
    GST_STREAM_TYPE_PCM_ZERO,
    GST_STREAM_TYPE_ENCODED,
    GST_STREAM_TYPE_DTS_CD,
    GST_STREAM_TYPE_DSD,
    GST_STREAM_TYPE_ERROR
} gst_stream_type_t;

typedef enum stream_formats {
    STREAM_FORMAT_UNKNOWN = -1,
    STREAM_FORMAT_DD_CH,
    STREAM_FORMAT_DD_ATMOS,
    STREAM_FORMAT_DDP_CH,
    STREAM_FORMAT_DDP_ATMOS,
    STREAM_FORMAT_MAT_CH,
    STREAM_FORMAT_MAT_ATMOS,
    STREAM_FORMAT_THD_CH,
    STREAM_FORMAT_THD_ATMOS,
    STREAM_FORMAT_DTSX,
    STREAM_FORMAT_DTS_CD,
    STREAM_FORMAT_DSD,
    STREAM_FORMAT_PCM,
    STREAM_FORMAT_PCM_ZERO,
    STREAM_FORMAT_AAC,
    STREAM_FORMAT_WMA,
    STREAM_FORMAT_MP3,
    STREAM_FORMAT_ALS,
};

typedef enum {
    GST_SOURCE_FORMAT_PCM,
    GST_SOURCE_FORMAT_IEC61937,
    GST_SOURCE_FORMAT_DSD,
    GST_SOURCE_FORMAT_UNKNOWN
} gst_source_format_t;

typedef enum {
    GST_DEVICE_INACTIVE,
    GST_DEVICE_ACTIVE,
} gst_device_status_t;

typedef enum {
    PCM_NO_POSTPROC,
    PCM_DOLBY_DAP_POSTPROC,
    PCM_DTS_VIRTUALX_POSTPROC,
} gst_pcm_postproc_path;

typedef enum {
    DSD_PATH_NATIVE,
    DSD_PATH_NON_NATIVE,
} gst_dsd_path;

typedef enum { LATENCY_UNSET,
    LATENCY_NORMAL,
    LATENCY_LOW } latency_val;

static const struct {
    gchar *pa_pos_name;
    GstAudioChannelPosition gst_pos;
} pa_gst_ch_pos_table[] = {
    {"mono", GST_AUDIO_CHANNEL_POSITION_MONO},
    {"front-left", GST_AUDIO_CHANNEL_POSITION_FRONT_LEFT},
    {"front-right", GST_AUDIO_CHANNEL_POSITION_FRONT_RIGHT},
    {"front-center", GST_AUDIO_CHANNEL_POSITION_FRONT_CENTER},
    {"lfe", GST_AUDIO_CHANNEL_POSITION_LFE1},
    {"rear-left", GST_AUDIO_CHANNEL_POSITION_REAR_LEFT},
    {"rear-right", GST_AUDIO_CHANNEL_POSITION_REAR_RIGHT},
    {"front-left-of-center", GST_AUDIO_CHANNEL_POSITION_FRONT_LEFT_OF_CENTER},
    {"front-right-of-center", GST_AUDIO_CHANNEL_POSITION_FRONT_RIGHT_OF_CENTER},
    {"rear-center", GST_AUDIO_CHANNEL_POSITION_REAR_CENTER},
    {"side-left", GST_AUDIO_CHANNEL_POSITION_SIDE_LEFT},
    {"side-right", GST_AUDIO_CHANNEL_POSITION_SIDE_RIGHT},
    {"top-front-left", GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_LEFT},
    {"top-front-right", GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_RIGHT},
    {"top-front-center", GST_AUDIO_CHANNEL_POSITION_TOP_FRONT_CENTER},
    {"top-center", GST_AUDIO_CHANNEL_POSITION_TOP_CENTER},
    {"top-rear-left", GST_AUDIO_CHANNEL_POSITION_TOP_REAR_LEFT},
    {"top-rear-right", GST_AUDIO_CHANNEL_POSITION_TOP_REAR_RIGHT},
    {"top-side-left", GST_AUDIO_CHANNEL_POSITION_TOP_SIDE_LEFT},
    {"top-side-right", GST_AUDIO_CHANNEL_POSITION_TOP_SIDE_RIGHT},
    {"top-rear-center", GST_AUDIO_CHANNEL_POSITION_TOP_REAR_CENTER},
    {"front-left-wide", GST_AUDIO_CHANNEL_POSITION_WIDE_LEFT},
    {"front-right-wide", GST_AUDIO_CHANNEL_POSITION_WIDE_RIGHT},
    {"surround-left", GST_AUDIO_CHANNEL_POSITION_SURROUND_LEFT},
    {"surround-right", GST_AUDIO_CHANNEL_POSITION_SURROUND_RIGHT}};

typedef struct {
   guint dec_ch_config;
   gint v_lfe;
   guint dmx_config;
   gint dmx_bypass;
} direct_decoding_config_t;


#ifdef PP_CONFIG_ENABLED
struct PPElement {
    /** Name */
    std::string name;
    /** Processor */
    uint16_t type;
    /** module id */
    std::string module_id;
};

/** Topology representing PP elements with its codec type */
struct PPTopology {
    /** Codec extension */
    std::string codec;
    /** PP elements list */
    std::list<PPElement> elements;
};
#endif /* PP_CONFIG_ENABLED */

#define MAXRATE 384000
#define SINKOFFLOAD0 "offload0"
#define GST_DEVICE_NAMELEN (2048)

#define LATENCY_MARGIN 0.15  // Margin (percent) to handle scheduling jitter and elements with negligible latency
#define LATENCY_MARGIN_HIGH 4.5 // Margin (percent) to handle processing of 32bit PCM data in the pipeline

/* Default values for static params */
#define GST_DOLBY_SPKR_MASK 1039
#define GST_DOLBY_VIRT_FRONT_ANGLE 15
#define GST_DOLBY_VIRT_SURR_ANGLE 30
#define GST_DOLBY_VIRT_HIEGHT_ANGLE 15
#define GST_DTS_SPKR_MASK 47
#define GST_DTS_SETT1CCMODE 1
#define GST_DTS_EXTPP_BASSLEVEL 0.334
#define GST_DTS_EXTPP_DYNAMICS 0.3
#define GST_DTS_EXTPP_SPEAKERSIZE 3
#define GST_DTS_TBHDX_SMALL_SPKR_MASK 7
#define GST_DTSX_PRO_ENABLEDIRECTMODE 1
#define GST_DTSX_PRO_ENABLEBLINDPARMA 1
#define GST_DTSX_PRO_NODIALNORM 0
#define GST_DTS_DISABLE_IMAX 0
#define GST_DTS_ENABLE_PRO 0
#define GST_DOLBY_VIRT_REAR_SURR_ANGLE 0

#define AROUND_PAR_EFFECT_STRENGTH_SPATIAL_RECOMMENDED 50

#define QAP_DAP_CPDP_HEIGHT_FILTER_DISABLED (0)
#define QAP_DAP_CPDP_HEIGHT_FILTER_FRONT_FIRING (1)
#define QAP_DAP_CPDP_HEIGHT_FILTER_UP_FIRING (2)
#define QAP_DAP_CPDP_REGULATOR_RELAXATION_AMOUNT_DEFAULT (96)
#define QAP_DAP_CPDP_REGULATOR_TP_AMOUNT_DEFAULT (16)
#define QAP_DAP_CPDP_PREGAIN_DEFAULT (0)
#define QAP_DAP_CPDP_PREGAIN_DEFAULT (0)
#define QAP_DAP_CPDP_SYSTEM_GAIN_DEFAULT (0)
#define QAP_DAP_CPDP_POSTGAIN_DEFAULT (0)
#define QAP_DAP_CPDP_CALIBRATION_BOOST_DEFAULT (0)
#define QAP_DAP_CPDP_VOLUME_MODELER_CALIBRATION_FRAC_BITS (4u)
#define QAP_DAP_CPDP_VOLMAX_BOOST_MIN (0)
#define QAP_DAP_CPDP_VOLMAX_BOOST_DEFAULT (144)
#define QAP_DAP_CPDP_VOLMAX_BOOST_MAX (192)
#define QAP_DAP_CPDP_VOLUME_LEVELER_OUT_TARGET_DEFAULT (-320)
#define QAP_DAP_LEVELER_IN_TARGET_DOLBY -496
#define QAP_DAP_LEVELER_OUT_TARGET_DOLBY_NO_AMP -496

#define DAP_CPDP_PROCESS_1                          (0)
#define DAP_CPDP_PROCESS_2                          (1)
#define DAP_CPDP_PROCESS_2_LTRT                     (2)
#define DAP_CPDP_PROCESS_5_1                        (3)
#define DAP_CPDP_PROCESS_7_1                        (5)
#define DAP_CPDP_PROCESS_5_1_2                      (6)
#define DAP_CPDP_PROCESS_7_1_2                      (7)
#define DAP_CPDP_PROCESS_2_HEADPHONE                (8)
#define DAP_CPDP_PROCESS_2_HEADPHONE_HEIGHT         (9)
#define DAP_CPDP_PROCESS_5_1_4                     (12)
#define DAP_CPDP_PROCESS_7_1_4                     (13)

#define DAP_VL_ITL_MULTICHANNEL_PCM (-432)
#define DAP_VL_ITL_STEREO_PCM       (-320)
#define DAP_VL_ITL_DOLBY            (-496)
#define DAP_VL_OTL                  (-320)
#define DAP_VL_OTL_DOLBY_NO_AMP     (-496)

/**
 * @name Speaker pair index definitions
 * These specify the index of each allowed set of speakers in the bitmask.
 * @{
 */
#define AR_SPEAKER_L_R_INDEX       (0)  /**< L/R       (2 speakers) */
#define AR_SPEAKER_C_INDEX         (1)  /**< C         (1 speaker)  */
#define AR_SPEAKER_LFE_INDEX       (2)  /**< LFE       (1 speaker)  */
#define AR_SPEAKER_LS_RS_INDEX     (3)  /**< Ls/Rs     (2 speakers) */
#define AR_SPEAKER_LRS_RRS_INDEX   (4)  /**< Lrs/Rrs   (2 speakers) */

#define AR_SPEAKER_CS_INDEX        (5)  /**< Cs        (1 speaker)  */
#define AR_SPEAKER_LC_RC_INDEX     (6)  /**< Lc/Rc     (2 speakers) */
#define AR_SPEAKER_LW_RW_INDEX     (7)  /**< Lw/Rw     (2 speakers) */

#define AR_SPEAKER_LFH_RFH_INDEX   (8)  /**< Lfh/Rfh   (2 speakers) */
#define AR_SPEAKER_LTF_RTF_INDEX   (9)  /**< Ltf/Rtf   (2 speakers) */
#define AR_SPEAKER_LTM_RTM_INDEX   (10) /**< Ltm/Rtm   (2 speakers) */
#define AR_SPEAKER_LTR_RTR_INDEX   (11) /**< Ltr/Rtr   (2 speakers) */
#define AR_SPEAKER_LRH_RRH_INDEX   (12) /**< Lrh/Rrh   (2 speakers) */

#define AR_SPEAKER_LSC_RSC_INDEX   (13) /**< Lsc/Rsc   (2 speakers) */
#define AR_SPEAKER_LS1_RS1_INDEX   (14) /**< Ls1/Rs2   (2 speakers) */
#define AR_SPEAKER_LS2_RS2_INDEX   (15) /**< Ls2/Rs2   (2 speakers) */
#define AR_SPEAKER_LRS1_RRS1_INDEX (16) /**< Lrs1/Rrs1 (2 speakers) */
#define AR_SPEAKER_LRS2_RRS2_INDEX (17) /**< Lrs2/Rrs2 (2 speakers) */
#define AR_SPEAKER_LCS_RCS_INDEX   (18) /**< Lcs/Rcs   (2 speakers) */
#define AR_SPEAKER_SH_INDEX        (19) /**< Sh        (1 speaker)  */
/** @} */

/** @brief Limit of speaker mask indices */
#define AR_SPEAKER_MASK_MAX_INDEX (AR_SPEAKER_SH_INDEX)

/** @brief Creates a speaker mask for the given speaker (pair) index */
#define AR_SPEAKER_MASK(X)             ((unsigned long)1 << AR_SPEAKER_##X##_INDEX)

/**
 * @anchor speaker_masks
 * @name Speaker mask definitions
 * These are the bitmasks for each pair of speakers (or single speaker).
 * Bitmasks for more complex speaker configurations can be built up from these
 * masks. Not all possible speaker masks will be valid: see the relevant
 * specification to determine if a particular speaker configuration is valid.
 * @{
 */
#define AR_SPEAKER_L_R_MASK       AR_SPEAKER_MASK(L_R)       /**< L/R       (2 speakers) */
#define AR_SPEAKER_C_MASK         AR_SPEAKER_MASK(C)         /**< C         (1 speaker)  */
#define AR_SPEAKER_LFE_MASK       AR_SPEAKER_MASK(LFE)       /**< LFE       (1 speaker)  */
#define AR_SPEAKER_LS_RS_MASK     AR_SPEAKER_MASK(LS_RS)     /**< Ls/Rs     (2 speakers) */
#define AR_SPEAKER_LRS_RRS_MASK   AR_SPEAKER_MASK(LRS_RRS)   /**< Lrs/Rrs   (2 speakers) */

#define AR_SPEAKER_CS_MASK        AR_SPEAKER_MASK(CS)        /**< Cs        (1 speaker)  */
#define AR_SPEAKER_LC_RC_MASK     AR_SPEAKER_MASK(LC_RC)     /**< Lc/Rc     (2 speakers) */
#define AR_SPEAKER_LW_RW_MASK     AR_SPEAKER_MASK(LW_RW)     /**< Lw/Rw     (2 speakers) */

#define AR_SPEAKER_LFH_RFH_MASK   AR_SPEAKER_MASK(LFH_RFH)   /**< Lfh/Rfh   (2 speakers) */
#define AR_SPEAKER_LTF_RTF_MASK   AR_SPEAKER_MASK(LTF_RTF)   /**< Ltf/Rtf   (2 speakers) */
#define AR_SPEAKER_LTM_RTM_MASK   AR_SPEAKER_MASK(LTM_RTM)   /**< Ltm/Rtm   (2 speakers) */
#define AR_SPEAKER_LTR_RTR_MASK   AR_SPEAKER_MASK(LTR_RTR)   /**< Ltr/Rtr   (2 speakers) */
#define AR_SPEAKER_LRH_RRH_MASK   AR_SPEAKER_MASK(LRH_RRH)   /**< Lrh/Rrh   (2 speakers) */

#define AR_SPEAKER_LSC_RSC_MASK   AR_SPEAKER_MASK(LSC_RSC)   /**< Lsc/Rsc   (2 speakers) */
#define AR_SPEAKER_LS1_RS1_MASK   AR_SPEAKER_MASK(LS1_RS1)   /**< Ls1/Rs2   (2 speakers) */
#define AR_SPEAKER_LS2_RS2_MASK   AR_SPEAKER_MASK(LS2_RS2)   /**< Ls2/Rs2   (2 speakers) */
#define AR_SPEAKER_LRS1_RRS1_MASK AR_SPEAKER_MASK(LRS1_RRS1) /**< Lrs1/Rrs1 (2 speakers) */
#define AR_SPEAKER_LRS2_RRS2_MASK AR_SPEAKER_MASK(LRS2_RRS2) /**< Lrs2/Rrs2 (2 speakers) */
#define AR_SPEAKER_LCS_RCS_MASK   AR_SPEAKER_MASK(LCS_RCS)   /**< Lcs/Rcs   (2 speakers) */
#define AR_SPEAKER_SH_MASK        AR_SPEAKER_MASK(SH)        /**< SH        (1 speaker)  */

#define AR_SPEAKER_70_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK )

#define AR_SPEAKER_71_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LRS_RRS_MASK )

#define AR_SPEAKER_712_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_702_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                            | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_714_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                            | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_704_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                            | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_60_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LRS_RRS_MASK )

#define AR_SPEAKER_61_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK )

#define AR_SPEAKER_612_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                            | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_602_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_614_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                            | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_604_MASK ( AR_SPEAKER_L_R_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                            | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_50_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK )

#define AR_SPEAKER_51_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK )

#define AR_SPEAKER_512_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_502_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_514_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_504_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                            | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_40_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK)

#define AR_SPEAKER_41_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK )

#define AR_SPEAKER_412_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_402_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_414_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                            | AR_SPEAKER_LTR_RTR_MASK )

#define AR_SPEAKER_404_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTR_RTR_MASK )


#define AR_SPEAKER_312_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_302_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_20_MASK  ( AR_SPEAKER_L_R_MASK )

#define AR_SPEAKER_21_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK )

#define AR_SPEAKER_30_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK )

#define AR_SPEAKER_31_MASK  ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK )

#define AR_SPEAKER_212_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_202_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LTM_RTM_MASK )

#define AR_SPEAKER_211_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_201_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_311_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_301_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_411_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_401_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_511_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                            | AR_SPEAKER_SH_MASK )

#define AR_SPEAKER_501_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                            | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_SH_MASK )


/*
 * Dolby's Speaker Notation:
 *
 * L_R      : Left Right
 * C        : Center
 * LFE      : Low Frequency Effect
 * LS_RS    : Left Right Surround
 * LRS_RRS  : Left Right Rear Surround
 * LW_RW    : Left Right Wide
 * LTF_RTF  : Left Right Top Front
 * LTM_RTM  : Left Right Top Middle
 * LTR_RTR  : Left Right Top Rear
 * LFH_RFH  : Left Right Front Height
 */


/* extended speakers */

/* 9.1.6[3743] L_R, C, LFE, LS_RS, LRRS_RRS, LW_RW, LTM_RTM, LTF_RTF, LTR_RTR */
#define AR_SPEAKER_916_TFTMTR_EXT_MASK ( AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK \
                              | AR_SPEAKER_LFE_MASK |  AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                              | AR_SPEAKER_LW_RW_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTF_RTF_MASK \
                              | AR_SPEAKER_LTR_RTR_MASK )


/* ****** 4.x.x ****** */

/* 4.0.2[265] L_R, LS_RS, LFH_RFH */
#define AR_SPEAKER_402_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK)

/* 4.1.2[269] L_R, LFE, LS_RS, LFH_RFH */
#define AR_SPEAKER_412_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK \
                                    | AR_SPEAKER_LS_RS_MASK |  AR_SPEAKER_LFH_RFH_MASK)

/* 4.0.4[4617] L_R, LS_RS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_404_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                                      | AR_SPEAKER_LRH_RRH_MASK)

/* 4.1.4[4621] L_R, LFE, LS_RS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_414_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 4.0.4[2313] L_R, LS_RS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_404_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK \
                                      | AR_SPEAKER_LTR_RTR_MASK)

/* 4.1.4[2317] L_R, LFE, LS_RS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_414_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 4.0.4[4361] L_R, LS_RS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_404_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK \
                                      | AR_SPEAKER_LRH_RRH_MASK)

/* 4.1.4[4365] L_R, LFE, LS_RS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_414_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 4.0.4[1545] L_R, LS_RS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_404_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK)

/* 4.1.4[1549] L_R, LFE, LS_RS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_414_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 4.0.4[1289] L_R, LS_RS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_404_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK)

/* 4.1.4[1293] L_R, LFE, LS_RS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_414_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 4.0.4[3081] L_R, LS_RS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_404_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTM_RTM_MASK \
                                      | AR_SPEAKER_LTR_RTR_MASK)

/* 4.1.4[3085] L_R, LFE, LS_RS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_414_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 4.0.4[5129] L_R, LS_RS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_404_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTM_RTM_MASK \
                                      | AR_SPEAKER_LRH_RRH_MASK)

/* 4.1.4[5133] L_R, LFE, LS_RS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_414_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* ****** 5.x.x ****** */

/* 5.0.2[267] L_R, C, LS_RS, LFH_RFH */
#define AR_SPEAKER_502_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                    | AR_SPEAKER_LFH_RFH_MASK)

/* 5.1.2[271] L_R, C, LFE, LS_RS, LFH_RFH */
#define AR_SPEAKER_512_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                    | AR_SPEAKER_LS_RS_MASK |  AR_SPEAKER_LFH_RFH_MASK)

/* 5.0.4[4619] L_R, C, LS_RS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_504_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 5.1.4[4623] L_R, C, LFE, LS_RS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_514_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 5.0.4[2315] L_R, C, LS_RS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_504_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 5.1.4[2319] L_R, LFE, C, LS_RS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_514_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 5.0.4[4363] L_R, C, LS_RS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_504_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 5.0.4[4367] L_R, C, LFE, LS_RS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_514_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 5.0.4[1547] L_R, C, LS_RS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_504_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 5.0.4[1551] L_R, LFE, C, LS_RS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_514_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 5.0.4[1291] L_R, C, LS_RS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_504_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 5.1.4[1295] L_R, C, LFE, LS_RS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_514_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK| AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 5.0.4[3083] L_R, C, LS_RS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_504_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 5.1.4[3087] L_R, C, LFE, LS_RS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_514_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 5.0.4[5131] L_R, C, LS_RS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_504_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 5.1.4[5135] L_R, C, LFE, LS_RS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_514_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* ****** 6.x.x ****** */

/* 6.0.2[281] L_R, LS_RS, LRS_RRS, LFH_RFH */
#define AR_SPEAKER_602_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                    | AR_SPEAKER_LFH_RFH_MASK)

/* 6.1.2[285] L_R, LFE, LS_RS, LRS_RRS, LFH_RFH */
#define AR_SPEAKER_612_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                    | AR_SPEAKER_LRS_RRS_MASK |  AR_SPEAKER_LFH_RFH_MASK)

/* 6.0.4[4633] L_R, LS_RS, LRS_RRS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_604_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                      | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 6.1.4[4637] L_R, LFE, LS_RS, LRS_RRS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_614_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 6.0.4[2329] L_R, LS_RS, LRS_RRS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_604_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 6.1.4[2333] L_R, LFE, LS_RS, LRS_RRS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_614_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 6.0.4[4377] L_R, LS_RS, LRS_RRS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_604_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 6.0.4[4381] L_R, LFE, LS_RS, LRS_RRS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_614_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 6.0.4[1561] L_R, LS_RS, LRS_RRS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_604_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                      | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 6.0.4[1565] L_R, LFE, LS_RS, LRS_RRS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_614_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 6.0.4[1305] L_R, LS_RS, LRS_RRS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_604_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                      | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 6.1.4[1309] L_R, LFE, LS_RS, LRS_RRS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_614_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 6.0.4[3097] L_R, LS_RS, LRS_RRS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_604_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK\
                                      | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 6.1.4[3101] L_R, LFE, LS_RS, LRS_RRS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_614_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 6.0.4[5145] L_R, LS_RS, LRS_RRS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_604_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 6.1.4[5135] L_R, LFE, LS_RS, LRS_RRS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_614_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_LFE_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* ****** 7.x.x ****** */

/* 7.0.2[283] L_R, C, LS_RS, LRS_RRS, LFH_RFH */
#define AR_SPEAKER_702_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                    | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK)

/* 7.1.2[287] L_R, C, LFE, LS_RS, LRS_RRS, LFH_RFH */
#define AR_SPEAKER_712_FH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                    | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LS_RS_MASK |  AR_SPEAKER_LFH_RFH_MASK)

/* 7.0.4[4635] L_R, C, LS_RS, LRS_RRS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_704_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 7.1.4[4639] L_R, C, LFE, LS_RS, LRS_RRS, LTF_RTF, LRH_RRH */
#define AR_SPEAKER_714_TFRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                                      | AR_SPEAKER_LRH_RRH_MASK)

/* 7.0.4[2331] L_R, C, LS_RS, LRS_RRS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_704_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 7.1.4[2335] L_R, LFE, C, LS_RS, LRS_RRS, LFH_RFH, LTR_RTR */
#define AR_SPEAKER_714_FHTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK \
                                      | AR_SPEAKER_LTR_RTR_MASK)

/* 7.0.4[4379] L_R, C, LS_RS, LRS_RRS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_704_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 7.0.4[4383] L_R, C, LFE, LS_RS, LRS_RRS, LFH_RFH, LRH_RRH */
#define AR_SPEAKER_714_FHRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK \
                                      | AR_SPEAKER_LRH_RRH_MASK)

/* 7.0.4[1563] L_R, C, LS_RS, LRS_RRS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_704_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 7.0.4[1567] L_R, LFE, C, LS_RS, LRS_RRS, LTF_RTF, LTM_RTM */
#define AR_SPEAKER_714_TFTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTF_RTF_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK)

/* 7.0.4[1307] L_R, C, LS_RS, LRS_RRS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_704_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK | AR_SPEAKER_LTM_RTM_MASK)

/* 7.1.4[1311] L_R, C, LFE, LS_RS, LRS_RRS, LFH_RFH, LTM_RTM */
#define AR_SPEAKER_714_FHTM_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK| AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LFH_RFH_MASK \
                                      | AR_SPEAKER_LTM_RTM_MASK)

/* 7.0.4[3099] L_R, C, LS_RS, LRS_RRS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_704_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LTR_RTR_MASK)

/* 7.1.4[3103] L_R, C, LFE, LS_RS, LRS_RRS, LTM_RTM, LTR_RTR */
#define AR_SPEAKER_714_TMTR_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK \
                                      | AR_SPEAKER_LTR_RTR_MASK)

/* 7.0.4[5147] L_R, C, LS_RS, LRS_RRS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_704_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LS_RS_MASK \
                                      | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK | AR_SPEAKER_LRH_RRH_MASK)

/* 7.1.4[5151] L_R, C, LFE, LS_RS, LRS_RRS, LTM_RTM, LRH_RRH */
#define AR_SPEAKER_714_TMRH_EXT_MASK (AR_SPEAKER_L_R_MASK | AR_SPEAKER_C_MASK | AR_SPEAKER_LFE_MASK \
                                      | AR_SPEAKER_LS_RS_MASK | AR_SPEAKER_LRS_RRS_MASK | AR_SPEAKER_LTM_RTM_MASK \
                                      | AR_SPEAKER_LRH_RRH_MASK)

/** @} */

/**
 * @brief Tests whether the given speaker mask represents a single speaker (as
 * opposed to a pair of speakers).
 */
#define AR_SPEAKER_IS_SINGLE(MASK)    \
    (   (MASK == AR_SPEAKER_C_MASK)   \
    ||  (MASK == AR_SPEAKER_LFE_MASK) \
    ||  (MASK == AR_SPEAKER_CS_MASK)  \
    ||  (MASK == AR_SPEAKER_SH_MASK))

/** @brief Combined mask for all height speakers. */
#define AR_SPEAKER_HEIGHTS_MASK                 \
  ( AR_SPEAKER_LFH_RFH_MASK                     \
    | AR_SPEAKER_LTF_RTF_MASK                   \
    | AR_SPEAKER_LTM_RTM_MASK                   \
    | AR_SPEAKER_LTR_RTR_MASK                   \
    | AR_SPEAKER_LRH_RRH_MASK                   \
    | AR_SPEAKER_SH_MASK                        \
    )

#define AR_SPEAKER_EXTENDED_MASK                \
  ( AR_SPEAKER_CS_MASK                          \
    | AR_SPEAKER_LC_RC_MASK                     \
    | AR_SPEAKER_LSC_RSC_MASK                   \
    | AR_SPEAKER_LW_RW_MASK                     \
    | AR_SPEAKER_LS1_RS1_MASK                   \
    | AR_SPEAKER_LS2_RS2_MASK                   \
    | AR_SPEAKER_LRS1_RRS1_MASK                 \
    | AR_SPEAKER_LRS2_RRS2_MASK                 \
    | AR_SPEAKER_LCS_RCS_MASK                   \
    | AR_SPEAKER_LFH_RFH_MASK                   \
    | AR_SPEAKER_LRH_RRH_MASK                   \
    )

#define MAX_XML_FILE_NAME_LENGTH 1024
#define MAX_ENDPOINT_NAME_LENGTH 1024

namespace adk {

/*  Decoder elements */
struct LiveSourceDecoders {
    GstElement *avdec_dsd = NULL;
    GstElement *ddpdec = NULL;
    GstElement *matdec = NULL;
    GstElement *thdec = NULL;
    GstElement *dtsxdec = NULL;
    GstElement *decbin = NULL;
    GstElement *identitysink = NULL;
    GstElement *identitysrc = NULL;
    GstElement *livesrcdec = NULL;
};

/* Stream Parser elements */
struct LiveSourceParsers {
    GstElement *stream_detect = NULL;
    GstElement *pcm_stream_detect = NULL;
    GstElement *capsfilter = NULL;
};

/* DTS decoder properties */
struct DTSDecoderProperty {
    gint dts_spkr_mask_ = GST_DTS_SPKR_MASK;
    gint sett1ccmode_ = GST_DTS_SETT1CCMODE;
    gint tbhdx_small_spkr_mask_ = GST_DTS_TBHDX_SMALL_SPKR_MASK;
    gdouble extpp_basslevel_ = GST_DTS_EXTPP_BASSLEVEL;
    gdouble extpp_dynamics_ = GST_DTS_EXTPP_DYNAMICS;
    gint extpp_speakersize_ = GST_DTS_EXTPP_SPEAKERSIZE;
    gint dts_disable_imax_ = GST_DTS_DISABLE_IMAX;
    gint dts_enable_pro_ = GST_DTS_ENABLE_PRO;
    gboolean directmode_ = GST_DTSX_PRO_ENABLEDIRECTMODE;
    gboolean blindparma_ = GST_DTSX_PRO_ENABLEBLINDPARMA;
    gint nodialnorm_ = GST_DTSX_PRO_NODIALNORM;
};

/* stacks to keep track of elements in bins */
struct BinElementsStacks {
    std::stack<GstElement *> decoder_bin_stack;
    std::stack<GstElement *> pipeline_stack;
};

#define MAX_XML_FILE_NAME_LENGTH 1024
#define MAX_ENDPOINT_NAME_LENGTH 1024

/**
 * @brief Processing modes for products with DAP
 *
 * Further details can be found in the SIDM
 */
typedef enum datmos_dap_mode_e {
    /** Processing optimized for movie content */
    DATMOS_DAP_MOVIE = 0,
    /**< Processing optimized for music content */
    DATMOS_DAP_MUSIC,
    /**< Processing optimized for low dynamic range */
    DATMOS_DAP_NIGHT,
    DATMOS_DAP_OFF,
    DATMOS_DAP_DYNAMIC,
    DATMOS_DAP_GAME,
    DATMOS_DAP_VOICE,
    DATMOS_DAP_PERSONALIZE,
    DATMOS_DAP_CUSTOM_A,
    DATMOS_DAP_CUSTOM_B,
    DATMOS_DAP_CUSTOM_C,
    DATMOS_DAP_CUSTOM_D
} datmos_dap_mode;

typedef enum datmos_dap_virt_mode_e {
    DATMOS_VIRT_DISABLED = 0,
    DATMOS_VIRT_SPEAKER,
    DATMOS_VIRT_HEADPHONE
} datmos_dap_virt_mode;

typedef struct dlb_dap_channel_gain_settings_s
{
    int front;
    int center;
    int lfe;
    int surround;
    int height;
    int rear_surround;
    int rear_height;
}dlb_dap_channel_gain_settings;

/**
 * @brief Static parameter structure
 */
#ifdef MELOD_DOLBY_PP_PLUGINS
typedef struct dpf_param_static_datmos_dap_s {
    /** If set, Bass extraction is enabled in DAP. Default: disabled*/
    int b_bass_extraction_enable;
    /** Frequency for bass extraction in DAP. Default: 0 (disabled). */
    unsigned int bass_cutoff;
    /** Bass extraction LFE gain. Default: 0  Allowed: -36 to 0 */
    unsigned int bass_lfe_gain;
    /** If set, surround virtualization is enabled in DAP. Allowed values are Speaker, Headphone or Disabled. Default: disabled */
    int virt_mode;
    /** Sets the angle between the central listening plane and the listener for
     the front speaker pair, in degrees on [0, 30] */
    unsigned int front_angle;
    /** Sets the angle between the central listening plane and the listener for
     the height speaker pair, in degrees on [0, 30] */
    unsigned int height_angle;
    /** Sets the angle between the central listening plane and the listener for
     the height speaker pair, in degrees on [0, 30] */
    unsigned int rear_height_angle;
    /** Sets the angle between the central listening plane and the listener for
     the surround speaker pair, in degrees on [0, 30] */
    unsigned int surr_angle;
    /** Sets the angle between the central listening plane and the listener for
     the rear surround speaker pair, in degrees on [0, 30] */
    unsigned int rear_surr_angle;
    /**< Control: Mask indicating speaker presence */
    uint64_t speakers;
    /* Updated speaker mask */
    uint64_t updated_speakers;
    bool is_speakers_updated;
    //char xml_file_name[MAX_XML_FILE_NAME_LENGTH];
    std::string xml_file_name;
    //char endpoint_name[MAX_ENDPOINT_NAME_LENGTH];
    std::string endpoint_name;
    bool xml_file_success;
    bool xml_file_set;
    int endpoint_name_set;
    bool endpoint_name_success;
    bool is_static_params_updated;
    bool virt_dedicated_center_enable;
} dpf_param_static_datmos_dap;

/**
 * @brief Dynamic parameter structure
 */
typedef struct dpf_param_dynamic_datmos_dap_s {
    /** Surround boost */
    int surround_boost;
    /** If set, height filter is enabled in DAP. Default: enabled */
    int b_height_filter;
    /** If set, the Volume Leveler output target level is set to -20.0 dBFS.
     Default: enabled */
    int b_vlamp;
    /** Volume Modeler calibration level, in decibels on [-20, 20] */
    double vmcal;
    /** If set, upmixing is enabled in DAP. Default: enabled */
    int b_surroundmode;
    /** If set, center spreading of surround decoder is enabled in DAP. Default: disaabled */
    int b_surroundcenterspread;
    /** Requested processing mode, DATMOS_DAP_MOVIE by default */
    //datmos_dap_mode mode;
    int mode;
    int b_volume_modeler;
    int height_filter_enable;
    int volume_cal_boost;
    int vol_max_boost;
    int b_media_intelligence;
    int pregain;
    int post_gain;
    int system_gain;
    /** Front channels gains. */
    int ch_gains_front;
    /** Center channel gain.*/
    int ch_gains_center;
    /** LFE channel gain.*/
    int ch_gains_lfe;
    /**  Surround channels gains. */
    int ch_gains_surround;
    /** Height channels gains. */
    int ch_gains_height;
    /** Rear surround channels gains. */
    int ch_gains_rear_surround;
    /** Rear height channels gains. */
    int ch_gains_rear_height;
    int b_dialog_enhancer;
    int dialog_enhancer_amount;
    int dialog_enhancer_ducking;
    int audio_regulator_en;
    int audio_regulator_relaxation_amount;
    int audio_regulator_speaker_dist_en;
    int audio_regulator_timbre_preservation;
    int volume_leveler_en;
    int volume_leveler_amount;
    int volume_leveler_in_target;
    int volume_leveler_out_target;
    int mi_vol_leveler_en;
    int mi_ieq_en;
    int mi_dialog_enhancer_en;
    int mi_surround_boost_en;
    int is_valid_mi_vol_leveler;
    int is_valid_mi_ieq;
    int is_valid_mi_surround_boost;
    int is_valid_mi_dialog_enhancer;
    int intelligent_equalizer_en;
    int intelligent_equalizer_amount;
    int b_bass_enhancement_enable;
    int bass_enhancement_boost;
    int bass_enhancement_cutoff_freq;
    int bass_enhancement_width;
    bool active_mix_enable;
} dpf_param_dynamic_datmos_dap;

/**
 * Configurable DAP parameters
 */
struct dap_dbus_handle {
    dpf_param_static_datmos_dap static_params;
    dpf_param_dynamic_datmos_dap dynamic_params;
};

/* structure for channel configuration */
typedef struct dlb_dap_channel_format {
    int ground_channel_num; /**< number of ground channels */
    int height_channel_num; /**< number of height channels */
    int lfe; /**< is lfe channel present    */

    int channel_num; /**< ground + height + lfe     */
} dlb_dap_channel_format_t;

/* DAP property set */
typedef struct dap_param {

    /* dialog enhancer*/
    dialog_enhancer_t de_var;

    /* volume leveler */
    volume_leveler_t volume;

    /* virtual bass */
    virtual_bass_t virt_bass;

    /* bass enhancer */
    bass_enhancer_t bass_enhancer;

    /* virtulizer */
    virtualizer_t virtualizer;

    /* audio regultor tuning */
    regulator_t regulator;

    /* audio regulator */
    audio_regulator_t audio_regulator;

    /* media intelligence */
    media_intelligence_t media_intelligence;

    /* intelligent equilizer */
    intelligent_equalizer_t intelligent_equalizer;

    /* Channel Gains settings */
    dlb_dap_channel_gain_settings channel_gains;

    /* volume max boost level */
    int32_t volmax_boost;

    /* system gain */
    int32_t system_gain;

    /* post gain */
    int32_t post_gain;

    /* surround boost */
    int32_t surround_boost;

    /* pregain */
    int32_t pregain;

    /* rear height filter mode */
    int32_t rear_height_filter_mode;

    /* height filter mode */
    int32_t height_filter_mode;

    /* volume modeler enable */
    bool volume_modeler_enable;

    /* surround decoder enable */
    bool surrond_decoder_enable;

    /* surround decoder centre spreading enable */
    bool surround_decoder_center_spreading_enable;

    /* calibartion boost */
    bool calibration_boost;

    /* volume modeler calibration boost */
    bool volume_modeler_calibration;

    /* enable bass extraction */
    bool bass_extraction_enable;

    /* set bass extraction cutoff freq */
    int32_t bass_extraction_cutoff_freq;

    /* set bass extraction lfe gain*/
    int32_t bass_extraction_lfe_gain;

    /* Active mixing enable/disable. */
    int active_mix_enable;

    /* check flags for each props */

    bool is_media_intelligence_set;bool is_bass_extraction_cutoff_freq_set;bool is_bass_extraction_enable_set;bool is_post_gain_set;bool is_pregain_set;bool is_surround_boost_set;bool audio_optimizer_enable;bool process_optimizer_enable;bool pass_through;

    bool is_rear_height_filter_mode_set;bool is_height_filter_mode_set;bool is_process_optimizer_enable_set;bool is_audio_optimizer_enable_set;bool is_volume_modeler_enable_set;bool is_surround_decoder_center_spreading_enable_set;bool is_surrond_decoder_enable_set;bool is_calibration_boost_set;bool is_volume_modeler_calibration_set;bool is_output_mode_set;bool is_volmax_boost_set;bool is_regualtor_tuning_set;bool is_system_gain_set;bool is_pass_through_set;
} dap_params_t;
#endif
/*structure to store dsd properties*/
struct dsd_props {
    int32_t channels;
    int32_t sample_rate;
    int32_t dsd_type;
};

/* structure representing information about each PP plugin */
struct PPPlugins {
    std::string factoryname;
    std::string plugin_name;
    uint32_t topologyId = -1;
    uint32_t app_type = -1;
    GstElement *element;
};

/* structure representing codec based PP plugins */
struct CodecPlugin {
    std::string codec_name;  // For example, codec name can be x-ac3, x-eac3, x-mat, x-dts, x-others(for  non-dolby/non-dts)
    std::vector<PPPlugins> PPPluginVector;
};

/* structure representing codec based topology */
struct CodecBasedPPTopology {
    std::vector<CodecPlugin> CodecPluginVector;
};

#ifdef DUALMONO_ENABLED
/* structure representing dual mono channel configuration */
typedef enum {
    DUAL_MONO_PLAY_STEREO,
    DUAL_MONO_PLAY_LEFT,
    DUAL_MONO_PLAY_RIGHT,
    UNKNOWN
} dual_mono_channel_config_t;

/* structure representing dual mono details */
struct DualMonoInfo {
    gboolean is_current_stream_dual_mono;
    gchar *decbin_pad_name;
    dual_mono_channel_config_t dual_mono_channel_config_;
    /* Elements Dual Mono Audio */
    GstElement *dualmonobin;
    GstElement *de_interleave;
    GstElement *multi_queue;
    GstElement *input_selector;
    GstElement *audio_converter;
    GstElement *audio_converter_filter;
    GMutex mutex;
    GMutex mutex_de_interleave;
    GCond cond;
};
#endif /* DUALMONO_ENABLED */

typedef struct {
    gint capture_frequency;
    guint8 capture_channels;
    gchar capture_format[16];
    guint8 channels;
    gint dsd_type;
    std::vector<std::string> channel_map;
    gchar encoding[16];
} dsd_prop_t;

//structures for MeloD Properties
struct MelodBassManagementProps {
    uint16_t enable; //bmgt_par_enable_t.enable
    bool sub_woofer_out;
    std::string surround_speaker_left;
    std::string surround_speaker_right;
    bool spk_surr_height_left;
    bool spk_surr_height_right;
    uint16_t corner_freq_bass_stage1; //bmgt_par_auto_setup_t.stage1_freq
    uint16_t corner_freq_bass_stage2; //bmgt_par_auto_setup_t.stage2_freq
    int32_t lfe_gain; //bmgt_par_lfe_sub_gain_t.lfe_gain
    int32_t sub_gain; //bmgt_par_lfe_sub_gain_t.sub_gain
    int32_t input_gain; //bmgt_par_io_gain_param_t.input_gain
    int32_t output_gain; //bmgt_par_io_gain_param_t.output_gain
};

struct MelodDRCProps {
    uint16_t enable; //mbdrc_par_drc_state_t.enable
    std::string mode;
    int16_t ref_level; //mbdrc_par_mode_t.refLevel
};

struct MelodMatrixProps {
    uint16_t enable; //matrix_par_state_t.enable
    std::string mode;
};

struct MelodAroundProProps {
    uint16_t enable; //around_par_state_t.enable
    uint16_t effect; //around_par_effect_t.strength_surround
    std::string mode;
};

struct MelodProps {
    MelodBassManagementProps bass_management;
    MelodDRCProps drc;
    MelodMatrixProps matrix;
    MelodAroundProProps around_pro;
};

class MediaPlayerPrivate {
 private:
    /* Live and non-live source common elements */
    enum class GstElemPropType {
        kDirect,
        kPointer
    };

    struct DecodeBinDelayParams {
        uint32_t sampling_rate;
        uint8_t channels;
        std::string bit_depth;
    };
    struct DelayFields {
        // False if the pipeline delay must be recomputed at the first
        // opportunity
        bool pipeline_delay_valid = false;
        bool margin_high_needed = false;

        uint64_t src_delay = 0;
        uint64_t gst_pipeline_delay = 0;
        uint64_t pp_bin_delay = 0;
        uint64_t decode_bin_delay = 0;
        uint64_t sink_delay = 10000;
        uint64_t pa_delay = 0;
        uint64_t user_latency = 0;
        uint64_t ttp_offset = 0;
        // TODO: Add different defaults for different types of elements
        const uint64_t kDecDelayDefault = 90000;
        const uint64_t kPluginDelayDefault = 90000;
    };
    struct gcharFree {
        void operator()(const gchar* b) {
            g_free((gchar *)b);
        }
    };


    typedef struct {
        guint32 timeLow;
        guint16 timeMid;
        guint16 timeHiAndVersion;
        guint16 clockSeq;
        guint8 node[6];
    } effect_uuid_t;
    struct DSPEffectModule {
        char *effect_name;
        effect_uuid_t uuid;
        char uuid_str[40];
    };
    struct DSPTopology {
        char * topo_name;
        uint32_t topoid;
        uint32_t app_type;
        std::vector<struct DSPEffectModule> effect_modules;
    };
    std::vector<struct DSPTopology> dsp_topos_;
    // map {DbusPropName: Property_type(Basic or Structure), ElementPropertyName, ElementPropertyType, FunctionPointer(in case of struct prop)}
    typedef std::unordered_map<std::string, std::tuple<GstElemPropType, std::string, Types, std::function<void(void *)>>> PPTable;
    std::unordered_map<std::string, PPTable> pp_prop_match;

    // Delay Table with custom hash
    using DelayFunction = std::function<uint64_t(GstElement *element)>;

    // Delay Variables
    DelayFields delay_fields;
    std::unordered_map<std::string, DelayFunction> delay_map_;

    //type defined to hold the properties of decoder exposed by mediaplayer-lib that
    //    are not the properties exposed by the gstreamer element
    //map {PropertyName: PropertyName, PropertyType,
    //    GetFunctionPointer, SetFunctionPointer}
    typedef std::unordered_map<std::string, std::tuple<std::string, Types, std::function<void(void *, int *)>, std::function<void(void *, int *)>>> DTable;
    std::unordered_map<decoder_t, DTable> dec_prop_match;

    GstPipeline *pipeline_ = NULL;
    GstCaps *caps_ = NULL;
    DecodeBinDelayParams params_;
    GstElement *pulsesink_ = NULL;
    GstElement *pulsedirectsrc_ = NULL;
    GstElement *pulsedirectsink_ = NULL;
    GstElement *filesink_ = NULL;
    GstElement *pulsesrc_ = NULL;
    GstElement *ttpoffsetadder_ = NULL;
    GstElement *playsink_ = NULL;
    GstElement *accumulator_ = NULL;
    GstElement *bm_capsfilter_ = NULL;
    GstElement *dolby_audio_convert_ = NULL;
    GstElement *dolby_caps_filter_ = NULL;


    // Dummy ppbin
    GstElement *postprocbin_ = NULL;

    /* Live source decoders and parsers */
    LiveSourceDecoders livesrc_decoders_;
    LiveSourceParsers livesrc_parsers_;

    /* Live source decoder bin element */
    GstElement *decoder_bin_ = NULL;

    /* Stack to maintain elements in pipeline */
    BinElementsStacks bin_ele_stacks_;

    /* PP topology */
    CodecBasedPPTopology codec_topology_;

    /* Post-Processing bin */
    GstElement *post_processing_bin_ = NULL;

    /* Vector to maintain order of PP plugins from topology */
    std::vector<GstElement *> plugin_vector_;

    GstElement *volume_plugin_ = NULL;

#ifdef MELOD_DOLBY_PP_PLUGINS
    /* Live source PP elements */
    GstElement *datdownmix_ = NULL;
    GstElement *dap_ = NULL;
    GstElement *oar_ = NULL;
    GstElement *audioresampler_ = NULL;
    GstElement *soundx_ = NULL;
    GstElement *mcdyn_ = NULL;

#ifdef BASEMACHINE_qcs40x
    GstPad *melod_bin_src_pad_ = NULL;
    GstPad *melod_bin_sink_pad_ = NULL;
    GstElement *melod_postproc_bin_ = NULL;
    GstElement *melod_current_ = NULL;  // last linked element in melod bin
    GstElement *melod_bassmanagement_ = NULL;
    GstElement *melod_matrix_ = NULL;
    GstElement *melod_around_ = NULL;
    GstElement *melod_drc_ = NULL;
    GstElement *melod_audioconvert_u32le_ = NULL;
    GstElement *melod_audioconvert_s32le_ = NULL;
    GstElement *melod_audioconvert_matrix_ = NULL;
    GstElement *melod_audioconvert_around_ = NULL;
    GstElement *melod_audioconvert_bm_ = NULL;
    GstElement *melod_capsfilter_format_ = NULL;
    GstElement *melod_capsfilter_matrix_ = NULL;
    GstElement *melod_capsfilter_around_ = NULL;
    GstElement *melod_capsfilter_bm_ = NULL;
    // flag to check presence of bm in db/config tool for live source path
    bool is_melod_bm_present_ = false;
    // dont add DRC in melodBin when "Regular dolby graph" being used.
    bool disable_drc_ = false;
#endif
#endif
    std::map<std::string, GstElement *> PluginNameToElement{
        {adk::mediaplayerlib::kAudioResampler, NULL},
        {adk::mediaplayerlib::kDatDownmix, NULL},
        {adk::mediaplayerlib::kDap, NULL},
        {adk::mediaplayerlib::kSoundx, NULL},
        {adk::mediaplayerlib::kMcdyn, NULL},
        {adk::mediaplayerlib::kNeuralX, NULL},
        {adk::mediaplayerlib::kAudioConvert, NULL},
        {adk::mediaplayerlib::kCapsFilter, NULL},
        {adk::mediaplayerlib::kADspPostProc, NULL},
        {adk::mediaplayerlib::kDrift, NULL},
    };

    std::map<std::string, bool> is_bm_enable{
        {"x-ac3", false},
        {"x-eac3", false},
        {"x-mat", false},
        {"x-dts", false},
        {"Others", false},
    };

    bool disable_ddp_force_timeslice_decoding_ = false;
    gst_codec_type_t cur_codec_type_ = GST_CODEC_TYPE_UNKNOWN;
    gst_codec_type_t new_codec_type_ = GST_CODEC_TYPE_UNKNOWN;
    std::string current_codec_;
    gchar *sink_name_ = "splitter_music";
    setup_info_t player_info_;

    guint64 spkr_mask_ = 1039;

#ifdef MELOD_DOLBY_PP_PLUGINS
    DTSDecoderProperty dtsdecprops_;

    gst_dolby_graph_type_t dolby_graph_ = GST_GRAPH_TYPE_IIDK;
    gst_dts_graph_type_t dts_graph_ = GST_GRAPH_TYPE_DTSX_ONLY;
#endif
    gst_pcm_postproc_path pcm_postproc_path_ = PCM_NO_POSTPROC;
    gboolean pause_frames_ = FALSE;
    gboolean stream_type_unknown_ = FALSE;
    gchar *cur_device_name_ = NULL;
    latency_val latency_ = LATENCY_UNSET;
    gboolean dsd_path_ = DSD_PATH_NON_NATIVE;
    gboolean chosen_dsd_path_ = DSD_PATH_NON_NATIVE;
    gst_stream_type_t cur_stream_type_;
    gst_stream_type_t cur_pcm_decoded_stream_type_ = GST_STREAM_TYPE_ERROR;
    gst_device_status_t device_status_;
    bool enforce_pcm_ = false;

    GstElement *uridecodebin_ = NULL;
    GstAppSrc *appsrc_ = NULL;
    GstStructure *sink_props_ = NULL;

    bool set_source_buffer_ = false;
    bool is_raw_format_ = false;
    bool is_wake_lock_ = false;
    bool is_live_src_ = false;
    bool is_ttp_enabled_ = true;
    bool is_stream_pcm_ = false;
    bool is_stream_dsd_ = false;
    bool is_doldy_direct_decoding_enabled_ = false;
    bool is_dap_enabled_ = false;
    bool is_relaunch_ = false;
    bool is_decoder_dap_enabled_ =  false;
    bool decode_only_ = false;
    bool is_mat_tuning_mode_enabled = false;
    // enable flag to force dap mode to music
    bool dlb_dap_music_profile_ = 0;

    // Gst Elements
    std::thread thread_;
    std::mutex mutex_, mutex_playing_;
    std::condition_variable cond_, cond_playing_;
    volatile bool thread_running_ = false;
    std::unique_lock<std::mutex> lock_;

    std::mutex idle_source_mutex_;
    int64_t seek_value_;
    std::vector<std::string> prop_list_;

    // mutex to hold dbus process
    std::mutex dbus_mutex_;

    GMainLoop *main_loop_;
    GMainContext *thread_main_context_;
    GSource *source_ = NULL;
    std::mutex pipeline_mutex_;

#ifdef BASEMACHINE_qcs40x
    sd_bus_slot *slot = NULL, *player_slot = NULL, *vm_match_slot = NULL;
#ifdef PP_CONFIG_ENABLED
    sd_bus_slot *ppconfig_match_slot = NULL;
#endif /* PP_CONFIG_ENABLED */
    sd_bus *d_bus = NULL;
    /* Bus for the PulseAudio communication */
    sd_bus *pa_d_bus = NULL;
    // map to match the effects uuid with element names <uuid, element_name>;
    std::unordered_map<std::string, std::string> effects_uuid_map;
    using GetAllFunction = int (*)(sd_bus_message *, void *, sd_bus_error *);
    std::unordered_map<std::string, std::tuple<std::string, std::string, GetAllFunction>> pp_elem_dbus_params_map;
#endif

#ifdef BASEMACHINE_IPQx
    GDBusConnection *connection_ = NULL;
    GDBusProxy *proxy_ = NULL;
    guint dbus_id_ = 0;
    guint registration_id_ = 0;
#endif

    std::map<MediaPlayer::Tag, std::string> metadata_;
    MediaPlayer::StreamType stream_type_;
    std::string app_name_;
    MediaPlayer::State control_only_mediaplayer_state_;
    bool mute_state_ = false;
    double volume_ = 1.0;
    bool local_cover_art_ = false;
    std::chrono::nanoseconds seek_offset_ = std::chrono::nanoseconds(0);
    bool skip_async_ = false;
    MediaPlayer::LoopMode loop_mode_ = MediaPlayer::LoopMode::None;
    bool shuffle_status_ = false;
    bool compressed_offload_flag_ = false;
    std::unique_ptr<adk::config::Config> config_;
    bool higher_sample_rate_flag_ = false;
    double avs_speech_volume_;
    // to read from db whether to enable melod stereo virtualization or not
    bool melod_stereo_virtualization_ = false;

    // to read the drc reference levels per stream from db
    int16_t dolby_drc_reference_level_;
    int16_t dts_drc_reference_level_;
    int16_t pcm_drc_reference_level_;

    double rate_ = 1.0;
    double min_rate_ = 1.0;
    double max_rate_ = 1.0;
    int sample_rate_ = 0;
    const gchar *format_;
    std::string source_format_;
    int channel_count_ = 1;
    guint64 channel_mask_ = 0;
    /* Blocksize and capture-interval for pulsedirectsrc */
    int blocksize_ = 0;
    guint64 capture_interval_ = 0;
    std::string active_player_;
    std::map<std::string, std::string> player_list_;
    double drift_value_ = 0;

#ifdef BASEMACHINE_qcs40x
    int hw_channel_count_ = 0;
    int hw_height_channels_ = 0;
    int melod_flag_ = 0;
    std::unique_ptr<adk::config::Config> audiomanager_config_;
    // max channels supported by bass management is 12
    std::vector<uint16_t> channel_position_;
    std::vector<std::string> channel_string_;
#endif

    std::function<void(MediaPlayer::ErrorType error_type, std::string error_msg,
        std::string debug_msg)>
        onError;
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
    std::function<void(void)> onPlayPause;
    std::function<void(void)> onStop;
    std::function<void(double)> onRateChangeRequest;
    std::function<void(uint64_t)> onTotalPipelineDelayChange;
    std::function<void(uint64_t)> onPlaybackLatencyChange;

    void SetPropertiesFromDB();
    void WakeLockToggle(bool lock, std::string lock_name, int delay_ms);
#ifdef MELOD_DOLBY_PP_PLUGINS
#ifdef BASEMACHINE_qcs40x
    void CreateMelodPostprocBin();
#endif
    bool RelaunchPipeline();
    int CreateDolbyPPBin(GstElement *element);
    int CreateVirtualxPPBin(GstElement *element);
#endif
    int link_topology_plugins();
    int CreateDecoders();
    GstCaps *SetDSDNonNativeCaps(GstCaps *caps);
    std::string get_prop_from_list(std::string prop_list, std::string key);
    void get_dsd_props_from_proplist (std::vector<format_info_t> supported_formats_, dsd_prop_t *dsd_prop);
    GstCaps *GetGstCaps(PASourceDeviceInfo_t info);
    static gboolean IsNonDolbyCodec(gst_codec_type_t codec_type);
    char *StreamTypeToString(gst_stream_type_t stream_type, gst_codec_type_t codec_type);
    guint64 GetChannelMaskFromChannelMap(guint8 channels, std::vector<std::string> channel_map);
    gint GetChannelPositionFromString(gchar *str);
    void GetLatencyPropsFromAm();
    uint64_t ComputeTTPOffset(uint64_t mpldelay, bool get_params_from_am);
    int PABusInit();
    void ReadDSPTopologies();
    void ParseDbusReplyDSPTopologies(sd_bus_message *reply);
    void setSnakeTopoProps(GstElement *element, uint32_t topo_id);
    bool HandleNonMusicStreamVolume(std::string name);
    void ReadDRCreferenceLevelfromDB();

 public:
    MediaPlayerPrivate();
    ~MediaPlayerPrivate();
    bool Init(std::string app_name, MediaPlayer::StreamType type,
        MediaPlayer::Flags flags, MediaPlayer::Properties props);
    bool SetSource(setup_info_t info);
    int CreateSourceBin(setup_info_t info);
    bool SetSource(std::string uri);
    bool MakePPPlugins();
    bool CreatePPTopologyElements();
    bool SetDefaultPPElements();
    bool CheckCodec();
    bool SetSource(MediaPlayer::MediaInfo info,
        std::function<void(size_t size)> needDataCb,
        std::function<void(uint64_t offset)> seekDataCb,
        std::function<void(void)> enoughDataCb);
    bool SetSource(std::function<void(size_t size)> needDataCb,
        std::function<void(uint64_t size)> seekDataCb,
        std::function<void(void)> enoughDataCb);
    void SetPreferredSinkLatencyInMilliSeconds(std::chrono::milliseconds latency);
    void DeviceRemoved();
    int RemoveElementsFromBin(GstElement *element,
        std::stack<GstElement *> bin_stack);
#ifdef MELOD_DOLBY_PP_PLUGINS
    void SetDolbyGraph(std::string graph);
    void SetVirtualXGraph(std::string graph);
#endif
    bool PushBuffer(void *data, size_t size);
    bool PushBuffer(void *data, size_t size, std::chrono::nanoseconds duration,
        std::chrono::nanoseconds timestamp);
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
    void SetOnErrorCb(std::function<void(MediaPlayer::ErrorType error_type,
            std::string error_msg, std::string debug_msg)>
            onErrorCb);
    void SetOnEndOfStreamCb(std::function<void(void)> onEndOfStreamCb);
    void SetOnAsyncDoneCb(std::function<void(void)> onAsyncDoneCb);
    void SetOnStateChangedCb(
        std::function<void(MediaPlayer::State new_state)> onStateChangedCb);
    void SetOnMetadataChangedCb(std::function<void(void)> onMetadataChangedCb);
    void SetNextCb(std::function<void(void)> onNextCb);
    void SetPreviousCb(std::function<void(void)> onPreviousCb);
    void SetLoopModeChangeCb(
        std::function<void(MediaPlayer::LoopMode)> onLoopModeChangeCb);
    void SetShuffleStatusChangeCb(
        std::function<void(bool)> onShuffleStatusChangeCb);
    void SetBufferingCb(
        std::function<void(unsigned int buffering_percent)> onBufferingCb);
    void SetOnMuteUpdatedCb(
        std::function<void(bool mute_state)> onMuteUpdatedCb);
    void SetOnVolumeUpdatedCb(
        std::function<void(double volume)> onVolumeUpdatedCb);
    void SetPlayCb(std::function<void(void)> onPlayCb);
    void SetPauseCb(std::function<void(void)> onPauseCb);
    void SetPlayPauseCb(std::function<void(void)> onPlayPauseCb);
    void SetStopCb(std::function<void(void)> onStopCb);
    void SetOnRateChangeRequestCallback(std::function<void(double)> onRateChangeRequestCb);
    void SetOnTotalPipelineDelayChangeCb(std::function<void(uint64_t)> onPipelineDelayChangeCb);
    void SetOnPlaybackLatencyChangeCb(std::function<void(uint64_t)> onPlaybackLatencyChangeCb);

    std::function<void(MediaPlayer::MessageSignal msg_signal, bool status, std::string detected_format)> onMessageSignalCb_;
    void SendMessageSignal(MediaPlayer::MessageSignal msg_signal, bool status,
        std::string detected_format);
    void RegisterMessageSignalCallback(std::function<void(MediaPlayer::MessageSignal msg_signal, bool status, std::string detected_format)> onMessageSignalCb);

    void SystemWakeLockToggle(bool lock);
    MediaPlayer::State StateToEnum(GstState state);
    int InitElements();
    void SetCallbacks();
    void MetadataChanged();
    void StateChanged(MediaPlayer::State state);
    void PlaybackStatusChanged(MediaPlayer::State state);
    void ControlOnlyStateChanged(MediaPlayer::State state);
    static gboolean BusCallback(GstBus *bus, GstMessage *msg, gpointer data);
    static gboolean MainloopIsRunning(MediaPlayerPrivate *priv);
    static gboolean EmitSeekedSignalDelayed(MediaPlayerPrivate *priv);
    static gboolean EmitPropertyChangeSignalDelayed(MediaPlayerPrivate *priv);
    static void PadAdded(GstElement *dec, GstPad *pad, gpointer data);
    int DBusInit();
    void MPRISInit();

    MediaPlayer::Flags player_flags_;
#ifdef PP_CONFIG_ENABLED
    bool IsAudioManagerAvailable();
    PPElement ProcessPPElementInfo(sd_bus_message *msg);
    PPElement ProcessPPElement(sd_bus_message *msg);
    std::list<PPElement> ProcessPPElementList(sd_bus_message *msg);
    std::list<PPTopology> ProcessPPTopologyList(sd_bus_message *msg);
    void GetPPElementsList();
    void GetPPElementInfo(std::string element_name);
    bool CheckPPElement(std::string element_name);
    void GetPPTopologyInfo(std::string codec_name);
    void GetPPTopologyList();
    // This flag is to check weather PP Topology is read or not
    bool is_pp_topology_read = false;
    void ReadTopology();
    int HandlePPInterfaceAddedSignal(sd_bus_message *msg,
        std::string elem_name, std::string interface_name);
    static int PPConfigInterfaceAddedCb(
        sd_bus_message *msg, void *userdata, sd_bus_error *err);
#endif /* PP_CONFIG_ENABLED */
    void EmitSeekedSignal(gint64 value);
    void EmitPropertyChangeSignal(std::string property);
    static void MainloopThread(MediaPlayerPrivate *priv);
    const char *EnumToString(MediaPlayer::StreamType type);
    MediaPlayer::Result GstToMediaPlayerResult(GstStateChangeReturn ret);
    bool GstFlowReturnToBool(GstFlowReturn ret);
    static void FillMetadata(
        const GstTagList *list, const gchar *tag, gpointer user_data);
    void ClearMetadata();
    void GetActivePlayers();
    bool StopActivePlayers();
    void UpdatePlaybackStatus(std::string name);
    void UpdatePlayerList(std::string old_owner, std::string name);
    void RemovePlayerFromList(std::string unique_name);
    void CurrentPlayers();
    void InitGlobalSetting();
    void InitialiseMuteStatus();
    void InitialiseVolumeStatus();
    static void NeedDataCb(GstAppSrc *src, guint size, gpointer user_data);
    static void EnoughDataCb(GstAppSrc *src, gpointer user_data);
    static gboolean SeekDataCb(
        GstAppSrc *src, guint64 offset, gpointer user_data);
    static void SourceSetup(
        GstElement *pipeline, GstElement *source, gpointer user_data);
    static GstPadProbeReturn StreamDetectPadProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data);
    static GstPadProbeReturn PCMStreamDetectPadProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data);
    static GstPadProbeReturn DecodebinPadProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data);
    static void EncodedStreamDecodebinPadAddedCb(GstElement *element,
        GstPad *pad, gpointer user_data);
    static GstPadProbeReturn MelodBinPadProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data);
    static GstPadProbeReturn MelodFlushProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data);
    int LinkSink(GstElement *element);
    int AddDecoderToDecoderBin(GstElement *stream_parser, GstElement *element);
    bool AddMelodBinToPipeline();
    int LinkMelodBin(GstElement *element);
    void UpdateVolumeLeveler();
    int LinkDap(GstElement *element);
    void MelodBMInit();
    int EnableAudioconvertForDapPostprocessing(GstElement *element);

    void SetupDelayProbe(GstElement *element);
    static GstPadProbeReturn DelayPadProbeCallback(
        GstPad *pad, GstPadProbeInfo *info, gpointer user_data);
    void UpdateLatencyMargin(int sample_rate);

    static void ElementSetupCb(GstElement *pipeline, GstElement *element, gpointer user_data);
    static void DecodebinPadAddedCb(GstElement *element, GstPad *pad, gpointer data);
    void DBusDeinit();
    bool CanLoop();
    bool CanShuffle();
    bool CanGoNext();
    bool CanGoPrevious();
    MediaPlayer::StreamType GetStreamType();
    bool PlayCb();
    bool PauseCb();
    bool PlayPauseCb();
    bool StopCb();
    void SetHigherSampleRate(bool flag);

    void InitPPPropMatchTables();
    PPTable GetPPPropMatchTable(std::string elem_name);
    void UpdatePPElementStatus(std::string elem_name, bool status) {
        g_print("PP Element update: %s %d\n", elem_name.c_str(), (status ? 1 : 0));
    }

    GstElement *IsPPElementPresent(std::string name);
    void InitPPsWithSystemValue();

    void SetSrcDelay(uint64_t delay) {
        delay_fields.src_delay = delay;
    }

    template <typename T>
    void UpdateGstElemPropertyInt(std::string elem_name, std::string dbus_prop_name, T value) {
        ADK_LOG_INFO("%s, " LOGTAG " %s, %s, dbus property name : %s\n", app_name_.c_str(), __func__,
            elem_name.c_str(), dbus_prop_name.c_str());
        //GstElement *elem = gst_bin_get_by_name(GST_BIN(pipeline_), elem_name.c_str());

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
                SetElemPropertyInt(elem, std::get<1>(val), std::get<2>(val), value);
            } else {
                std::get<3>(val)(&value);
            }
            /*switch (std::get<0>(val)) {
                case GstElemPropType::kDirect:
                    if (std::get<3>(val) != nullptr) {
                        SetElemPropertyInt(elem, std::get<1>(val), std::get<2>(val), value);
                    } else {
                        std::get<3>(val)(&value);
                    }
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

    template <typename T>
    void SetElemPropertyInt(GstElement *elem, std::string prop_name, Types prop_type, T value) {
        ADK_LOG_INFO("%s, " LOGTAG " %s, element property name is : %s", app_name_.c_str(),
            __func__, prop_name.c_str());
        switch (prop_type) {
            case Types::kInt32:
                ADK_LOG_INFO("%s, " LOGTAG " %s, value being set is : %d", app_name_.c_str(),
                    __func__, static_cast<int32_t>(value));
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<int32_t>(value), NULL);
                int32_t v_int32;
                g_object_get(G_OBJECT(elem), prop_name.c_str(), &v_int32, NULL);
                ADK_LOG_INFO("%s, " LOGTAG " %s, value extracted after set : %d", app_name_.c_str(),
                    __func__, v_int32);
                break;
            case Types::kUint32:
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<uint32_t>(value), NULL);
                break;
            case Types::kInt64:
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<int64_t>(value), NULL);
                break;
            case Types::kUint64:
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<uint64_t>(value), NULL);
                break;
            case Types::kBool:
                ADK_LOG_INFO("%s, " LOGTAG " %s, value being set is : %d", app_name_.c_str(),
                    __func__, static_cast<bool>(value));
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<bool>(value), NULL);
                bool v_bool;
                g_object_get(G_OBJECT(elem), prop_name.c_str(), &v_bool, NULL);
                ADK_LOG_INFO("%s, " LOGTAG " %s, value extracted after set : %d", app_name_.c_str(),
                    __func__, v_bool);
                break;
            case Types::kDouble:
                ADK_LOG_INFO("%s, " LOGTAG " %s, value being set is : %lf", app_name_.c_str(),
                    __func__, static_cast<double>(value));
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<double>(value), NULL);
                double v_double;
                g_object_get(G_OBJECT(elem), prop_name.c_str(), &v_double, NULL);
                ADK_LOG_INFO("%s, " LOGTAG " %s, value extracted after set : %lf", app_name_.c_str(),
                    __func__, v_double);
                break;
            case Types::kUint8:
                g_object_set(G_OBJECT(elem), prop_name.c_str(), static_cast<uint8_t>(value), NULL);
            default:
                break;
        }
    }

    void UpdateGstElemPropertyChar(std::string elem_name, std::string dbus_prop_name, char *value);
    void UpdateGstElemPropertyStr(std::string elem_name, std::string dbus_prop_name, std::string value);
#ifdef MELOD_DOLBY_PP_PLUGINS
    struct dap_dbus_handle dap_props;
    void DapPropInitialize();
    uint64_t dlb_dap_update_static (struct dap_dbus_handle *u, GstElement *dap, gst_dolby_graph_type_t dolby_graph);
    void dlb_dap_update_dynamic (struct dap_dbus_handle *u, GstElement *dap);
    void InitDolbyRelated();
    void InitDolbyLPcmRelated();
    void UpdateItlOtl();
    void DlbDapUpdateChannelGains();
    void UpdateVolumeRelatedPropsOnDapModeUpdate(int32_t mode);
    void ModifyDrcReferenceLevel(int melod_drc_vol);
#endif
    void DirectDecodingConfigure(uint64_t *ch_mask);
    void ResetDirectDecodingConfigure();
    void SetDirectDecodingCHConfig(uint64_t * ch_mask , direct_decoding_config_t *direct_dec_params,
    gst_codec_type_t codec_type);
    int validate_extended_graph_spkr_mask(uint64_t spkr_mask);

#ifdef MELOD_DOLBY_PP_PLUGINS
    // Callback functions for handling Dap pointer properties
    void UpdateDapEnableStatus(void *value);
    void VirtualizerFrontSpeakerAngle(void *value);
    void VirtualizerSurroundSpeakerAngle(void *value);
    void VirtualizerRearSurroundSpeakerAngle(void *value);
    void VirtualizerHeightSpeakerAngle(void *value);
    void VirtualizerRearHeightSpeakerAngle(void *value);
    void IntelligentEqEnable(void *value);
    void IntelligentEqAmount(void *value);
    void VolumeLevelerAmount(void *value);
    void VolumeLevelerInTarget(void *value);
    void VolumeLevelerOutTarget(void *value);
    void VolumeLevelerEn(void *value);
    void DialogEnhancerEnable(void *value);
    void DialogEnhancerAmount(void *value);
    void DialogEnhancerDuckingAmt(void *value);
    void MiDialogEnhancerEn(void *value);
    void MiVolLevelerEn(void *value);
    void MiIeqEn(void *value);
    void MiSurroundBoostEn(void *value);
    void BassEnhancerEnable(void *value);
    void BassEnhancerBoostSet(void *value);
    void BassEnhancerCutoffFreq(void *value);
    void BassEnhancerWidthSet(void *value);
    void RegulatorEnable(void *value);
    void RegulatorSpeakerDistEnable(void *value);
    void RegulatorRelaxationAmount(void *value);
    void RegulatorTimbrePreservation(void *value);
    void DapVlampEn(void *value);
    void HeightFilterEn(void *value);
    void VolumeModelerCalibrationVmCal(void *value);
    void SetDapMode(void *value);
    void SetDlbMusicAppEn(void *value);
    void ProcessChannelGainsSet(void *value);
    void DapStaticPropUpdate(std::string key, void *value_p);
    void SoundxInMode(void *value);
    void SoundxOutMode(void *value);
    void McdMbhlIoMode(void *value);
    void PostProcessingStaticPropUpdate(std::string elem_name, std::string prop_name, Types type,
        void *value);

    // AudioSphere functions
    void SetAudioSphereStrength(void *value);

#endif
    // Delay Calculation functions
    void InitDelayTables();
    void UpdatePipelineDelay();
    uint64_t WalkPipeline(GstElement *elt, std::string indent);

    // Returns only the Gstreamer pipeline delay
    uint64_t GetGSTPipelineDelay();
    // Returns the total delay of gst pipeline and pulse sink
    uint64_t GetTotalDelay();
    //Returns the E2E TTP offset
    uint64_t GetTTPOffset();
    //Returns the drift value
    double GetDrift();

    //member variables to hold delay values
    uint64_t ddp_delay_;
    uint64_t dts_delay_;
    uint64_t neuralx_delay_;
    bool is_dap_pass_through_ = false;
    bool is_pcm_content_ = false;

    // This flag is set to false by player application in case it doesn't want
    // MPL to add ttp-offset. i.e. aptx-ad codec usecase.
    bool enable_ttpoffset_computation_ = true;

    //Decoder properties handlers
    void InitDecPropMatchTables();
    DTable GetDecPropMatchTable(decoder_t decoder);
    GstElement *IsDecoderAvailable(decoder_t decoder);
    int HandleDecoderSetProp(decoder_t decoder, std::string prop_name, void *value, Types type);
    int HandleDecoderGetProp(decoder_t decoder, std::string prop_name, void *value, Types type);
    void SetElemProperty(GstElement *elem, std::string prop_name, Types prop_type, void *value);
    void GetElemProperty(GstElement *elem, std::string prop_name, Types prop_type, void *value);
    void DecoderStaticPropUpdate(decoder_t decoder, std::string prop_name, Types type,
        void *value, int *r);
    void GetIDECSamplingRate(void *value, int *r);
    void GetIDECChConfig(void *value, int *r);
    void GetIDECDsdType(void *value, int *r);
    void GetIDECDecSamplFreq(void *value, int *r);
    void GetIDECOutputSamplingFrequency(void *value, int *r);
    void GetIDECDecChConfig(void *value, int *r);
    void SetIDECDecChConfig(void *value, int *r);
#ifdef MELOD_DOLBY_PP_PLUGINS
    void GetIDECDolbyDirectDecodingEn(void *value, int *r);
    void SetIDECDolbyDirectDecodingEn(void *value, int *r);
    void GetIDECDolbyGraph(void *value, int *r);
    void SetIDECDolbyGraph(void *value, int *r);
#endif
    int current_stream_format_ = STREAM_FORMAT_UNKNOWN;
    std::string get_current_stream_format();
    void stream_type_changed(gst_stream_type_t new_stream_type, gst_codec_type_t codec_type);
    void GetDetectedFormat(void *value, int *r);
    void GetIDECEnforcePCM(void *value, int *r);
    void SetIDECEnforcePCM(void *value, int *r);
    void IDECDecRestart(void *value, int *r);
    void IDECDSDPath(void *value, int *r);
    void SetUnknownPCMSampleCount (void *value, int *r);
#ifdef MELOD_DOLBY_PP_PLUGINS
    void GetDtsxProblindparma(void *value, int *r);
    void SetDtsxProblindparma(void *value, int *r);
    void GetDtsxProdirectmode(void *value, int *r);
    void SetDtsxProdirectmode(void *value, int *r);
    // MAT tuning mode
    void GetMatTuningMode (void *value, int *r);
    void SetMatTuningMode (void *value, int *r);
    void ConfigureMatTuningMode();
    void ResetMatTuningModeConfigure();
#endif
    void GetPcmSamplingRate(void *value, int *r);
    void GetPcmChConfig (void *value, int *r);
    dsd_props dsd_props_;
#ifdef DUALMONO_ENABLED
    /* Elements for Dual Mono Audio */
    DualMonoInfo dual_mono_info_;
    void GetIDECDualMonoChannelMode(void *value, int *r);
    void SetIDECDualMonoChannelMode(void *value, int *r);
    gboolean create_dual_mono_bin (MediaPlayerPrivate *priv);
    void update_dual_mono_bin (MediaPlayerPrivate *priv);
    static void cb_deinter_pad_added (GstElement *element, GstPad *pad, gpointer user_data);
    static void cb_deinter_no_more_pads (GstElement *element, gpointer user_data);
    void gst_activate_input_selector (MediaPlayerPrivate *priv);
    static GstPadProbeReturn cb_ignore_eos (GstPad *pad, GstPadProbeInfo *info,
        gpointer user_data);
    static GstPadProbeReturn cb_play_both_channel_data (GstPad *pad,
        GstPadProbeInfo *info, gpointer user_data);
    static GstPadProbeReturn cb_single_channel_playback (GstPad *pad,
        GstPadProbeInfo *info, gpointer user_data);
    static void gst_set_both_channel_playback (MediaPlayerPrivate *priv);
    static void gst_set_single_channel_playback (MediaPlayerPrivate *priv);
#endif /* DUALMONO_ENABLED */


    const char *codec_type_to_string(gst_codec_type_t codec_type);
    gboolean is_decoder_restart_valid(gst_codec_type_t codec_type, const char *decoder);

    // SD Bus method handlers.
#ifdef BASEMACHINE_qcs40x
    static gboolean ProcessDBusRequest(gint fd, GIOCondition cond, gpointer user_data);
    static int InitMuteCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int InitVolumeCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int PropertiesChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err);
    static int MprisPropertiesChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err);
    static int NameOwnerChangedCb(sd_bus_message *m G_GNUC_UNUSED, void *userdata, sd_bus_error *err G_GNUC_UNUSED);
    static int MethodHandlerCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    int HandlePropertyUpdateOnGstElement(std::string elem_name, sd_bus_message *m);
    int HandleEffectsPropertyUpdate(sd_bus_message *m);
    std::unordered_map<std::string, bool> ParseSupportedEffects(sd_bus_message *m);
    std::vector<std::string> GetEnabledPPElementsList();
    void InitPPElementWithSystemValue(std::string elem_name);
#ifdef MELOD_DOLBY_PP_PLUGINS
    static int DapGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int SoundxGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int McdynamicsGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int NeuralXGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int OarGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    static int AudioSphereGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);

    static int MelodGetAllCb(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
    void EmptyMelodBin();
    void MelodInit();
    void MelodLink();
    /* Member to hold the melod properties values from audio-manager. so that this member
    can be used when ever the melod property values are needed instead of reading from DB */
    MelodProps am_melod_props_;
    void MelodPropInitialize();
    uint16_t StrToCHID(std::string channel_str);
    uint16_t StrToCHIDAround(std::string channel_str);
    uint16_t StrToCHIDMatrix(std::string channel_str);
    GstAudioChannelPosition StrToGSTPosition(std::string channel_str);
    uint16_t PositionToCHIDMatrix(GstAudioChannelPosition position);
    uint16_t PositionToCHIDAround(GstAudioChannelPosition position);
    /* For the below member functions for handling the properies of meloD,
        BMHelper
        DRCHelper
        MatrixHelper
        AroundHelper
    The input parameter 'update_from_audio_manager' needs to be 'true' when
    called as part of handling meloD property updates from audio-manager */
    void BMHelper(std::string key, void *value_p, bool update_from_audio_manager = false);
    void DRCHelper(std::string key, void *value_p, bool update_from_audio_manager = false);
    void MatrixHelper(std::string key, void *value_p, bool update_from_audio_manager = false);
    void AroundHelper(std::string key, void *value_p, bool update_from_audio_manager = false);
    void ADSPPostProcHelper(std::string key, void *value_p);
#endif  // MELOD_DOLBY_PP_PLUGINS
#endif

    // GDBUS method handlers.
#ifdef BASEMACHINE_IPQx
    static gboolean GDBusInit(gpointer user_data);
    static void on_name_acquired(
        GDBusConnection *connection, const gchar *name, gpointer user_data);
    static void on_bus_acquired(
        GDBusConnection *connection, const gchar *name, gpointer user_data);
    static void on_name_lost(
        GDBusConnection *connection, const gchar *name, gpointer user_data);
    static GDBusProxy *CreateProxy(GDBusConnection *connection,
        std::string service, std::string object_path, std::string interface);
    static void GDBusPropertiesChangedCb(GDBusConnection *connection,
        const gchar *sender_name, const gchar *object_path,
        const gchar *interface_name, const gchar *signal_name,
        GVariant *parameters, gpointer user_data);
    void UpdateProperty(std::string name);
#endif

    //map {name used in dbus interface of pp: vtable of pp,
    //        name used during factory make of pp gstreamer element, DTable of pp}
    std::unordered_map<std::string, std::tuple<const sd_bus_vtable *, std::string, DTable>>
        dbus_info_for_pp;
    void InitDbusPPInfo();
    void DbusMPLInit();
    static int pp_get_property(sd_bus *bus, const char *path, const char *interface,
        const char *property, sd_bus_message *reply, void *userdata, sd_bus_error *error);
    void GetDapSpeakerPresenceMask(void *value, int *r);
    void GetDapVirtualizerProp(std::string property, void *value, int *r);
    void GetDapHeightFilterEn(void *value, int *r);
    void GetDapVolumeLevelerProp(std::string property, void *value, int *r);
    void GetDapVmcal(void *value, int *r);
    void GetDapIntelligentEquilizerProp(std::string property, void *value, int *r);
    void GetDapDialogEnhancerProp(std::string property, void *value, int *r);
    void GetDapMediaIntelligenceProp(std::string property, void *value, int *r);
    void GetDapBassEnhancerProp(std::string property, void *value, int *r);
    void GetDapAudioRegulatorProp(std::string property, void *value, int *r);
    void GetDapVlampEnProp(void *value, int *r);
    void GetDapDlbMusicAppEn(void *value, int *r);
    void GetDapProcessChannelGainsProp(void *value, int *r);
};
}  // namespace adk

#endif
