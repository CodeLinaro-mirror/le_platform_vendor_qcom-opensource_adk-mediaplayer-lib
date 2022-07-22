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
 */

#ifndef MEDIAPLAYER_STRINGS_H_
#define MEDIAPLAYER_STRINGS_H_
namespace adk {
namespace mediaplayerlib {
// src and sink strings
const char kPulseSrc[] = "pulsesrc";
const char kPulseDirectSrc[] = "pulsedirectsrc";
const char kPulseSink[] = "pulsesink";
const char kPulseDirectSink[] = "pulsedirectsink";

// Miscellaneous plugins
const char kIecParser[] = "iec61937parser";
const char kPcmDetector[] = "pcmdetector";
const char kIdentitySrc[] = "identity_src";
const char kIdentitySink[] = "identity_sink";
const char kCapsFilter[] = "capsfilter";
const char kTppOffsetAdder[] = "mpl-ttpoffsetadder";
const char kDrift[] = "drift";

// Decoder bin element strings
const char kAvdecDsd[] = "avdec_dsd";
const char kDdpDecoder[] = "ddp_decoder";
const char kMatDecoder[] = "mat_decoder";
const char kTrueHdDecoder[] = "truehd_decoder";
const char kDtsxDecoder[] = "dtsx_decoder";
const char kOar[] = "oar";
const char kAacDecoder[] = "avdec_aac";
const char kMp3Decoder[] = "mp3_decoder";

// Codec format strings
const char kDd[] = "DD";
const char kDdp[] = "DDP";
const char kMat[] = "MAT";
const char kTrueHd[] = "TrueHD";
const char kDdAtmos[] = "DD ATMOS";
const char kDdCh[] = "DD CH";
const char kDdpAtmos[] = "DDP ATMOS";
const char kDdpCh[] = "DDP CH";
const char kDts[] = "DTS";
const char kDtsCd[] = "DTS CD";
const char kMp3[] = "MP3";
const char kAac[] = "AAC";
const char kWma[] = "WMA";
const char kPcm[] = "PCM";
const char kPcm0[] = "PCM Zero";
const char kDsd[] = "DSD";
const char kUnknown[] = "UNKNOWN";

// Decoder Delay use case strings
const char kLiveSourceBin[] = "live_source_bin";
const char kAppSrc[] = "appsrc";
const char kUridecodeBin[] = "uridecode-bin";

// Post processing bin element strings
const char kDap[] = "dap";
const char kDatDownmix[] = "datdownmix";
const char kAudioResampler[] = "audioresampler";
const char kDatDownmixPassthrough[] = "datdownmix-passthrough";
const char kAudioResamplerPassthrough[] = "audioresampler-passthrough";
const char kSoundx[] = "soundx";
const char kMcdynamics[] = "mcdynamics";
const char kMcdyn[] = "mcdyn";
const char kNeuralX[] = "neuralx";
const char kMelod[] = "melod";
const char kMelodAudioConvDrc[] = "melodaudioconvertdrc";
const char kMelodMultibandDrc[] = "melodmultibanddrc";
const char kMelodBin[] = "melod_postproc_bin";
const char kMelodMatrix[] = "melodmatrix";
const char kMelodAround[] = "melodaround";
const char kMelodBassManagement[] = "melodbassmanagement";
const char kDrc[] = "DRC";
const char kMatrix[] = "Matrix";
const char kAround[] = "Around";
const char kBassMaagement[] = "BassMaagement";
const char kAudioConvert[] = "audioconvert";
const char kADspPostProc[] = "adsppostproc";
const char kAudioSphere[] = "AudioSphere"; // Reference/Dummy element name for AudioSphere DSP effect

// to support dualmono + dap single channel playback
const char kDualmonoDapAudioconvert[] =  "dualmono_dap_audioconvert";
const char kDualmonoDapFilter[] = "dualmono_dap_filter";

// AudioManager Dbus strings
const char kAMGlobalControllerIface[] = "com.qualcomm.qti.adk.audiomanager.global_controller";
const char kAMGlobalControllerObjPath[] = "/com/qualcomm/qti/adk/audiomanager/global_controller";
const char kAMDeviceControllerObjPath[] = "/com/qualcomm/qti/adk/audiomanager/device_controller";
const char kAMDeviceControllerIface[] = "com.qualcomm.qti.adk.audiomanager.device_controller";
const char kAMDapIface[] = "com.qualcomm.qti.adk.audiomanager.dap";
const char kAMSoundxIface[] = "com.qualcomm.qti.adk.audiomanager.virtualx.soundx";
const char kAMMcdynamicsIface[] = "com.qualcomm.qti.adk.audiomanager.virtualx.mcdynamics";
const char kAMNeuralXIface[] = "com.qualcomm.qti.adk.audiomanager.neuralx";
const char kAMServiceName[] = "com.qualcomm.qti.adk.audiomanager";
const char kDbusPropIface[] = "org.freedesktop.DBus.Properties";
const char kAMEffectsControllerObjPath[] = "/com/qualcomm/qti/adk/audiomanager/effects";
const char kAMEffectsControllerIface[] = "com.qualcomm.qti.adk.audiomanager.effects";
const char kAMMelodIface[] = "com.qualcomm.qti.adk.audiomanager.melod";
const char kAMAudioSphereIface[] = "com.qualcomm.qti.adk.audiomanager.audiosphere";
//TODO : Need to add the interface of oar once available
const char kAMOarIface[] = "";

// Snake topology Dbus strings
const char kQAHWServiceName[] = "org.PulseAudio.Ext.QAHW.PostProc";
const char kQAHWObjPath[] = "/org/pulseaudio/ext/qahw/postproc";
const char kDSPTopoIface[] = "org.PulseAudio.Ext.QAHW.PostProc";

#ifdef PP_CONFIG_ENABLED
const char kAMPPConfigurationObjPath[] = "/com/qualcomm/qti/adk/audiomanager/ppconfiguration";
const char kAMPPConfigurationInterface[] = "com.qualcomm.qti.adk.audiomanager.ppconfiguration";
#endif /* PP_CONFIG_ENABLED */

const char kDapUuid[] = "109ddea4d91c4969a2346fbe2ad0ef3a";
const char kSoundxUuid[] = "ba53503374c641d0b2b02545f17a3a3c";
const char kMcdynamicsUuid[] = "a380398a4f4e448d8a412b8f204a5605";
const char kNeuralXUuid[] = "339469476c68457581fb2d3b2d4b0dc2";
const char kMelodUuid[] = "3bb071bf73994f2ebc5e4037ee75a5ff";
const char kAudioSphereUuid[] = "4847e2759eac48c7bf700a1e4f3975d4";
//TODO : Need to add the uuid of oar once available
const char kOarUuid[] = "";

const char kPAAudioSphereUUID[] = "184e62ab-2d19-4364-9d1b-c0a40733866c";
const char kPABassPlusUUID[] = "985e018c-5584-4c5d-aa84-52f34cbbd21a";
const char kPAVoicePlusUUID[] = "25a114a1-00ce-424f-a6b0-531c4493b9ff";
const char kPAMultiBandLimiterUUID[] = "15ffc53e-7109-41c2-8c90-dbf3207fcd88";
const char kPAXOverUUID[] = "e3d46964-b567-48ca-ba56-87d66f756f00";

// DB keys
const char kDtsDisableImax[] = "mediaplayer.dts_disable_imax";
const char kDisableDtsCd[] = "mediaplayer.disable_dtscd";
const char kDdpDelay[] = "mediaplayer.ddp_delay";
const char kDtsDelay[] = "mediaplayer.dts_delay";
const char kNeuralxDelay[] = "mediaplayer.neuralx_delay";
const char kDolbyDrcReferenceLevel[] = "mediaplayer.dolby_drcreferencelevel";
const char kDtsDrcReferenceLevel[] = "mediaplayer.dts_drcreferencelevel";
const char kPcmDrcReferenceLevel[] = "mediaplayer.pcm_drcreferencelevel";

//adk-mediplayer-lib Dbus object path and interface common part
const char kMplDbusObjectPath[] = "/com/qualcomm/qti/adk/mediaplayerlib/";
const char kMplDbusInterface[] = "com.qualcomm.qti.adk.mediaplayerlib.";
}  // namespace mediaplayerlib
}  // namespace adk
#endif  //MEDIAPLAYER_STRINGS_H_
