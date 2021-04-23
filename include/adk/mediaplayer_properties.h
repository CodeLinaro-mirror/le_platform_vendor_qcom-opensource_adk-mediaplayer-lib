/*
 * Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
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

#include <vector>

/*********structure for format info****************/
typedef struct {
    std::string encoding_format_;
    std::string format_proplist_;
} format_info_t;

/*********structure for device sample spec****************/
typedef struct {
    std::string format_;
    uint32_t rate_;
    uint8_t channels_;
} PADeviceSampleSpec_t;

/*********structure for device info****************/
typedef struct {
    std::string name_;
    uint32_t id_;
    PADeviceSampleSpec_t sample_spec_;
    std::vector<format_info_t> supported_formats_;
    uint8_t channels_;
    std::vector<std::string> channel_map_;
    uint64_t buffer_size_ = UINT64_MAX;
    int16_t state_;//need to revisit for confirming if we need to use enum here.
    uint32_t card_;
    uint32_t owner_module_;
} PASourceDeviceInfo_t;

/********** structure to send for setting source***********/
typedef struct {
    PASourceDeviceInfo_t device_info;
} setup_info_t;

/************** data type to select decoder **********************************/
typedef enum decoder_list {
    DDP,
    MAT,
    THD,
    DTSX,
    DTSX_PRO,
    PCM,
    DSD,
#ifdef DUALMONO_ENABLED
    AAC,
#endif /* DUALMONO_ENABLED */
    IDEC
} decoder_t;

/*********** different data types ****************************/
enum class Types {
    kUnknown,
    kUint8,
    kUint16,
    kInt32,
    kUint32,
    kInt64,
    kUint64,
    kBool,
    kStr,
    kDouble,
    kVoidptr
};
