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
 *
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted (subject to the limitations in the
 * disclaimer below) provided that the following conditions are met:
 *
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *
 *     * Redistributions in binary form must reproduce the above
 *       copyright notice, this list of conditions and the following
 *      disclaimer in the documentation and/or other materials provided
 *       with the distribution.
 *
 *     * Neither the name of Qualcomm Innovation Center, Inc. nor the names of its
 *       contributors may be used to endorse or promote products derived
 *       from this software without specific prior written permission.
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

#include <cinttypes>
#include <cmath>

#include "mediaplayer-private.h"

namespace adk {

void MediaPlayerPrivate::InitPPPropMatchTables() {
    using std::placeholders::_1;
#ifdef MELOD_DOLBY_PP_PLUGINS
    PPTable dap_prop_match = {
        {"Mode", std::make_tuple(GstElemPropType::kDirect, "dap-profile", Types::kInt32, std::bind(&MediaPlayerPrivate::SetDapMode, this, _1))},
        {"SpeakerPresenceMask", std::make_tuple(GstElemPropType::kDirect, "output-speaker-mask", Types::kUint64, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "SpeakerPresenceMask", _1))},
        {"VirtualizationMode", std::make_tuple(GstElemPropType::kDirect, "virtualizer-enable", Types::kInt32, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "VirtualizationMode", _1))},
        {"FrontSpeakerAngle", std::make_tuple(GstElemPropType::kPointer, "virtualizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "FrontSpeakerAngle", _1))},
        {"SurroundSpeakerAngle", std::make_tuple(GstElemPropType::kPointer, "virtualizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "SurroundSpeakerAngle", _1))},
        {"RearSurroundSpeaker", std::make_tuple(GstElemPropType::kPointer, "virtualizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "RearSurroundSpeaker", _1))},
        {"HeightSpeakerAngle", std::make_tuple(GstElemPropType::kPointer, "virtualizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "HeightSpeakerAngle", _1))},
        {"RearHeightSpeakerAngle", std::make_tuple(GstElemPropType::kPointer, "virtualizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "RearHeightSpeakerAngle", _1))},
        {"HeightFilterEn", std::make_tuple(GstElemPropType::kDirect, "height-filter", Types::kInt32, std::bind(&MediaPlayerPrivate::HeightFilterEn, this, _1))},
        {"VolLevelerEnable", std::make_tuple(GstElemPropType::kDirect, "volume-leveler", Types::kBool, std::bind(&MediaPlayerPrivate::VolumeLevelerEn, this, _1))},
        {"UpmixEnable", std::make_tuple(GstElemPropType::kDirect, "surround-decoder-enable", Types::kBool, nullptr)},
        {"Vmcal", std::make_tuple(GstElemPropType::kDirect, "volume-modeler-calibration", Types::kInt32, std::bind(&MediaPlayerPrivate::VolumeModelerCalibrationVmCal, this, _1))},
        {"XmlFile", std::make_tuple(GstElemPropType::kDirect, "xml-file-location", Types::kStr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "XmlFile", _1))},
        {"IntelligentEqEnable", std::make_tuple(GstElemPropType::kPointer, "intelligent-equilizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::IntelligentEqEnable, this, _1))},
        {"IntelligentEqAmount", std::make_tuple(GstElemPropType::kPointer, "intelligent-equilizer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::IntelligentEqAmount, this, _1))},
        {"VolLevelerAmount", std::make_tuple(GstElemPropType::kPointer, "volume-leveler", Types::kVoidptr, std::bind(&MediaPlayerPrivate::VolumeLevelerAmount, this, _1))},
        {"VolLevelerInTarget", std::make_tuple(GstElemPropType::kPointer, "volume-leveler", Types::kVoidptr, std::bind(&MediaPlayerPrivate::VolumeLevelerInTarget, this, _1))},
        {"VolLevelerOutTarget", std::make_tuple(GstElemPropType::kPointer, "volume-leveler", Types::kVoidptr, std::bind(&MediaPlayerPrivate::VolumeLevelerOutTarget, this, _1))},
        {"DialogueEnhancerEnable", std::make_tuple(GstElemPropType::kPointer, "dialog-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DialogEnhancerEnable, this, _1))},
        {"DialogueEnhancerAmount", std::make_tuple(GstElemPropType::kPointer, "dialog-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DialogEnhancerAmount, this, _1))},
        {"DialogueEnhancerDucking", std::make_tuple(GstElemPropType::kPointer, "dialog-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DialogEnhancerDuckingAmt, this, _1))},
        {"SurroundBoost", std::make_tuple(GstElemPropType::kDirect, "surround-boost", Types::kInt32, nullptr)},
        {"CenterSpread", std::make_tuple(GstElemPropType::kDirect, "surround-decoder-center-spreading-enable", Types::kBool, nullptr)},
        {"DialogEnhancerEnable", std::make_tuple(GstElemPropType::kPointer, "media-intelligence", Types::kVoidptr, std::bind(&MediaPlayerPrivate::MiDialogEnhancerEn, this, _1))},
        {"MiVolLevelerEnable", std::make_tuple(GstElemPropType::kPointer, "media-intelligence", Types::kVoidptr, std::bind(&MediaPlayerPrivate::MiVolLevelerEn, this, _1))},
        {"IntEqEnable", std::make_tuple(GstElemPropType::kPointer, "media-intelligence", Types::kVoidptr, std::bind(&MediaPlayerPrivate::MiIeqEn, this, _1))},
        {"SurroundCompressorEnable", std::make_tuple(GstElemPropType::kPointer, "media-intelligence", Types::kVoidptr, std::bind(&MediaPlayerPrivate::MiSurroundBoostEn, this, _1))},
        {"VolumeModelerEnable", std::make_tuple(GstElemPropType::kDirect, "volume-modeler-enable", Types::kBool, nullptr)},
        {"VolumeMaxBoost", std::make_tuple(GstElemPropType::kDirect, "volume-boost", Types::kInt32, nullptr)},
        {"BassExtractionEnable", std::make_tuple(GstElemPropType::kDirect, "bass-extraction-enable", Types::kBool, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "BassExtractionEnable", _1))},
        {"BassLfeGain", std::make_tuple(GstElemPropType::kDirect, "bass-extraction-lfe-gain", Types::kInt32, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "BassLfeGain", _1))},
        {"BassCutoffFreq", std::make_tuple(GstElemPropType::kDirect, "bass-extraction-cutoff-freq", Types::kInt32, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "BassCutoffFreq", _1))},
        {"BassEnhancementEnable", std::make_tuple(GstElemPropType::kPointer, "bass-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BassEnhancerEnable, this, _1))},
        {"BassEnhancementBoost", std::make_tuple(GstElemPropType::kPointer, "bass-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BassEnhancerBoostSet, this, _1))},
        {"BassEnhancementCutoffFreq", std::make_tuple(GstElemPropType::kPointer, "bass-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BassEnhancerCutoffFreq, this, _1))},
        {"BassEnhancementWidth", std::make_tuple(GstElemPropType::kPointer, "bass-enhancer", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BassEnhancerWidthSet, this, _1))},
        {"PreGain", std::make_tuple(GstElemPropType::kDirect, "pregain", Types::kInt32, nullptr)},
        {"PostGain", std::make_tuple(GstElemPropType::kDirect, "post-gain", Types::kInt32, nullptr)},
        {"SystemGain", std::make_tuple(GstElemPropType::kDirect, "system-gain", Types::kInt32, nullptr)},
        {"CalibrationBoost", std::make_tuple(GstElemPropType::kDirect, "calibration-boost", Types::kInt32, nullptr)},
        {"AudioRegulatorEnable", std::make_tuple(GstElemPropType::kPointer, "audio-regulator", Types::kVoidptr, std::bind(&MediaPlayerPrivate::RegulatorEnable, this, _1))},
        {"RegulatorSpeakerDistortionEnable", std::make_tuple(GstElemPropType::kPointer, "audio-regulator", Types::kVoidptr, std::bind(&MediaPlayerPrivate::RegulatorSpeakerDistEnable, this, _1))},
        {"RegulatorRelaxationAmount", std::make_tuple(GstElemPropType::kPointer, "audio-regulator", Types::kVoidptr, std::bind(&MediaPlayerPrivate::RegulatorRelaxationAmount, this, _1))},
        {"RegulatorTimbrePreservation", std::make_tuple(GstElemPropType::kPointer, "audio-regulator", Types::kVoidptr, std::bind(&MediaPlayerPrivate::RegulatorTimbrePreservation, this, _1))},
        {"VlampEn", std::make_tuple(GstElemPropType::kDirect, "volume-leveler", Types::kBool, std::bind(&MediaPlayerPrivate::DapVlampEn, this, _1))},
        {"EndpointName", std::make_tuple(GstElemPropType::kDirect, "xml-endpoint", Types::kStr, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "EndpointName", _1))},
        {"MediaIntelligenceEnable", std::make_tuple(GstElemPropType::kDirect, "disable-mi-process", Types::kBool, nullptr)},
        {"VirtDedCenterEnable", std::make_tuple(GstElemPropType::kPointer, "virtualizer", Types::kBool, std::bind(&MediaPlayerPrivate::DapStaticPropUpdate, this, "VirtDedCenterEnable", _1))},
        {"ProcessChannelGains", std::make_tuple(GstElemPropType::kPointer, "process-channel-gains", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ProcessChannelGainsSet, this, _1))},
        {"ActiveMixEnable", std::make_tuple(GstElemPropType::kDirect, "active_mix_enable", Types::kBool, nullptr)},
        {"DlbMusicAppEn", std::make_tuple(GstElemPropType::kDirect,"", Types::kBool, std::bind(&MediaPlayerPrivate::SetDlbMusicAppEn, this, _1))}};

    PPTable adsppostproc_prop_match {
        {"Strength", std::make_tuple(GstElemPropType::kDirect, "EffectParams", Types::kInt32, std::bind(&MediaPlayerPrivate::SetAudioSphereStrength, this, _1))},
    };
    PPTable soundx_prop_match = {
        {"Interleaved", std::make_tuple(GstElemPropType::kDirect, "interleaved", Types::kBool, nullptr)},
        {"TlaTesting", std::make_tuple(GstElemPropType::kDirect, "tla-testing", Types::kBool, nullptr)},
        {"SoundxEn", std::make_tuple(GstElemPropType::kDirect, "soundx-en", Types::kBool, nullptr)},
        {"Discard", std::make_tuple(GstElemPropType::kDirect, "soundx-discard", Types::kBool, nullptr)},
        {"HeightDiscard", std::make_tuple(GstElemPropType::kDirect, "soundx-height-discard", Types::kBool, nullptr)},
        {"InMode", std::make_tuple(GstElemPropType::kDirect, "soundx-in-mode", Types::kInt32, std::bind(&MediaPlayerPrivate::SoundxInMode, this, _1))},
        {"OutMode", std::make_tuple(GstElemPropType::kDirect, "soundx-out-mode", Types::kInt32, std::bind(&MediaPlayerPrivate::SoundxOutMode, this, _1))},
        {"InGain", std::make_tuple(GstElemPropType::kDirect, "soundx-in-gain", Types::kDouble, nullptr)},
        {"OutGain", std::make_tuple(GstElemPropType::kDirect, "soundx-out-gain", Types::kDouble, nullptr)},
        {"DownMixCoEff", std::make_tuple(GstElemPropType::kDirect, "soundx-downmix-coeff", Types::kDouble, nullptr)},
        {"VirtualHeightEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-virtual-height-en", Types::kBool, nullptr)},
        {"VirtualHeightDecorrEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-virt-height-decorr-en", Types::kBool, nullptr)},
        {"VirtualHeightElevfltEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-virt-height-elevflt-en", Types::kBool, nullptr)},
        {"VirtualHeightSurroundEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-virt-height-sur-en", Types::kBool, nullptr)},
        {"VirtualHeightToneAdjust", std::make_tuple(GstElemPropType::kDirect, "soundx-virt-height-tone-adjust", Types::kInt32, nullptr)},
        {"VirtualHeightUpmixEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-height-upmix-en", Types::kBool, nullptr)},
        {"HeightUpmixDelay", std::make_tuple(GstElemPropType::kDirect, "soundx-height-upmix-delay", Types::kInt32, nullptr)},
        {"HeightUpmixHpbEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-height-upmix-hpb-en", Types::kBool, nullptr)},
        {"HeightUpmixHpbPan", std::make_tuple(GstElemPropType::kDirect, "soundx-height-upmix-hpb-pan", Types::kDouble, nullptr)},
        {"HeightUpmixQclsCutGain", std::make_tuple(GstElemPropType::kDirect, "soundx-height-upmix-qcls-cut-gain", Types::kDouble, nullptr)},
        {"HeightUpmixQclsBoostGain", std::make_tuple(GstElemPropType::kDirect, "soundx-height-upmix-qcls-boost-gain", Types::kDouble, nullptr)},
        {"Tshd2HorizEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-en", Types::kBool, nullptr)},
        {"Tshd2HorizCentFrntMix", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-centfrnt-mix", Types::kDouble, nullptr)},
        {"Tshd2HorizSurEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-en", Types::kBool, nullptr)},
        {"Tshd2HorizSurLevel", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-level", Types::kDouble, nullptr)},
        {"Tshd2HorizPercurSelEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-percursel-en", Types::kBool, nullptr)},
        {"Tshd2HorizFtrTbhdxEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-en", Types::kBool, nullptr)},
        {"Tshd2HorizFtrTbhdxProcMode", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-proc-mode", Types::kInt32, nullptr)},
        {"Tshd2HorizFrtTbhdxSpkSz", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-spk-sz", Types::kInt32, nullptr)},
        {"Tshd2HorizFrtTbhdxDynms", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-dynms", Types::kDouble, nullptr)},
        {"Tshd2HorizFrtTbhdxHpEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-hp-en", Types::kBool, nullptr)},
        {"Tshd2HorizFrtTbhdxHpOrder", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-hp-order", Types::kInt32, nullptr)},
        {"Tshd2HorizFrtTbhdxBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-bass-lvl", Types::kDouble, nullptr)},
        {"Tshd2HorizFrtTbhdxExtraBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-tbhdx-extbass", Types::kDouble, nullptr)},
        {"Tshd2HorizCtrTbhdxEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-en", Types::kBool, nullptr)},
        {"Tshd2HorizCtrTbhdxSpkSz", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-spk-sz", Types::kInt32, nullptr)},
        {"Tshd2HorizCtrTbhdxDynms", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-dynms", Types::kDouble, nullptr)},
        {"Tshd2HorizCtrTbhdxHpEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-hp-en", Types::kBool, nullptr)},
        {"Tshd2HorizCtrTbhdxHpOrder", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-hp-order", Types::kInt32, nullptr)},
        {"Tshd2HorizCtrTbhdxBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-bass-lvl", Types::kDouble, nullptr)},
        {"Tshd2HorizCtrTbhdxExtraBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-tbhdx-extbass", Types::kDouble, nullptr)},
        {"Tshd2HorizSurTbhdxEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-en", Types::kBool, nullptr)},
        {"Tshd2HorizSurTbhdxProcMode", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-proc-mode", Types::kInt32, nullptr)},
        {"Tshd2HorizSurTbhdxSpkSz", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-spk-sz", Types::kInt32, nullptr)},
        {"Tshd2HorizSurTbhdxDynms", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-dynms", Types::kDouble, nullptr)},
        {"Tshd2HorizSurTbhdxHpEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-hp-en", Types::kBool, nullptr)},
        {"Tshd2HorizSurTbhdxHpOrder", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-hp-order", Types::kInt32, nullptr)},
        {"Tshd2HorizSurTbhdxBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-bass-lvl", Types::kDouble, nullptr)},
        {"Tshd2HorizSurTbhdxExtraBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-tbhdx-extbass", Types::kDouble, nullptr)},
        {"Tshd2HorixLfeTbhdxEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-lfe-tbhdx-en", Types::kBool, nullptr)},
        {"Tshd2HorizLfeTbhdxSpkSz", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-lfe-tbhdx-spk-sz", Types::kInt32, nullptr)},
        {"Tshd2HorizLfeTbhdxBass", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-lfe-tbhdx-bass-lvl", Types::kDouble, nullptr)},
        {"Tshd2HorizLfeTbhdxGain", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-lfegain-level", Types::kDouble, nullptr)},
        {"Tshd2HorizFrtDefEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-def-en", Types::kBool, nullptr)},
        {"Tshd2HorizFrtDef", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-def-level", Types::kDouble, nullptr)},
        {"Tshd2HorizSurDefEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-def-en", Types::kBool, nullptr)},
        {"Tshd2HorizSurDef", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-def-level", Types::kDouble, nullptr)},
        {"Tshd2HorizCtrDefEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-def-en", Types::kBool, nullptr)},
        {"Tshd2HorizCtrDef", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-ctr-def-level", Types::kDouble, nullptr)},
        {"Tshd2HorizDialogCEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-diagc-en", Types::kBool, nullptr)},
        {"Tshd2HorizDialogC", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-diagc-level", Types::kDouble, nullptr)},
        {"Tshd2HorizFrtShpfEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-shpf-en", Types::kBool, nullptr)},
        {"Tshd2HorizFrtShpfFreq", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-frt-shpf-freq", Types::kInt32, nullptr)},
        {"Tshd2HorizSurShpfEnable", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-shpf-en", Types::kBool, nullptr)},
        {"Tshd2HorizSurShpfFreq", std::make_tuple(GstElemPropType::kDirect, "soundx-tshd2-horiz-sur-shpf-freq", Types::kInt32, nullptr)},
        {"InputSampleRate", std::make_tuple(GstElemPropType::kDirect, "soundx-input-sample-rate", Types::kInt32, nullptr)},
        {"AppFrtSpacehpfFreq", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-spacehpf-freq", Types::kDouble, nullptr)},
        {"AppSurSpacehpfFreq", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sur-spacehpf-freq", Types::kDouble, nullptr)},
        {"AppFrtTbhdxSpkSize", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-tbhdx-spksize", Types::kInt32, nullptr)},
        {"AppFrtTbhdxGain", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-tbhdx-tgain", Types::kDouble, nullptr)},
        {"AppFrtTbhdxHpr", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-tbhdx-hpr", Types::kDouble, nullptr)},
        {"AppFrtTbhdxExtBass", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-tbhdx-extbass", Types::kDouble, nullptr)},
        {"AppCtrTbhdxSpkSize", std::make_tuple(GstElemPropType::kDirect, "soundx-app-ctr-tbhdx-spksize", Types::kInt32, nullptr)},
        {"AppCtrTbhdxGain", std::make_tuple(GstElemPropType::kDirect, "soundx-app-ctr-tbhdx-tgain", Types::kDouble, nullptr)},
        {"AppCtrTbhdxHpr", std::make_tuple(GstElemPropType::kDirect, "soundx-app-ctr-tbhdx-hpr", Types::kDouble, nullptr)},
        {"AppCtrTbhdxExtBass", std::make_tuple(GstElemPropType::kDirect, "soundx-app-ctr-tbhdx-extbass", Types::kDouble, nullptr)},
        {"AppSurTbhdxSpkSize", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sur-tbhdx-spksize", Types::kInt32, nullptr)},
        {"AppSurTbhdxGain", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sur-tbhdx-tgain", Types::kDouble, nullptr)},
        {"AppSurTbhdxHpr", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sur-tbhdx-hpr", Types::kDouble, nullptr)},
        {"AppSurTbhdxExtBass", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sur-tbhdx-extbass", Types::kDouble, nullptr)},
        {"AppSubTbhdxSpkSize", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sub-tbhdx-spksize", Types::kInt32, nullptr)},
        {"AppSubTbhdxGain", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sub-tbhdx-tgain", Types::kDouble, nullptr)},
        {"AppSubTbhdxHpr", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sub-tbhdx-hpr", Types::kDouble, nullptr)},
        {"AppSubTbhdxExtBass", std::make_tuple(GstElemPropType::kDirect, "soundx-app-sub-tbhdx-extbass", Types::kDouble, nullptr)},
        {"OutSampleFreq", std::make_tuple(GstElemPropType::kDirect, "out-sample-freq", Types::kInt32, nullptr)}};

    PPTable mcdyn_prop_match = {
        {"McdProcessEnable", std::make_tuple(GstElemPropType::kDirect, "mcd-process-en", Types::kInt32, nullptr)},
        {"MbhlIoMode", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-io-mode", Types::kInt32, std::bind(&MediaPlayerPrivate::McdMbhlIoMode, this, _1))},
        {"MbhlMVolEnable", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-mvol-en", Types::kInt32, nullptr)},
        {"MbhlMVol", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-mvol-step", Types::kInt32, nullptr)},
        {"MbhlMVolMute", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-mvol-mute", Types::kInt32, nullptr)},
        {"MbhlEnable", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-en", Types::kInt32, nullptr)},
        {"MbhlOutputGain", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-output-gain", Types::kDouble, nullptr)},
        {"MbhlAntiClip", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-anticlip-lvl", Types::kDouble, nullptr)},
        {"MbhlCompAttacks", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-comp-attacks", Types::kInt32, nullptr)},
        {"MbhlLowCompDecay", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-lowcomp-decay", Types::kInt32, nullptr)},
        {"MbhlMidCompDecay", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-midcomp-decay", Types::kInt32, nullptr)},
        {"MbhlHighCompDecay", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-highcomp-decay", Types::kInt32, nullptr)},
        {"MbhlCompRatio", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-comp-ratio", Types::kDouble, nullptr)},
        {"MbhlMode", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-mode", Types::kInt32, nullptr)},
        {"MbhlBoost", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-boost", Types::kDouble, nullptr)},
        {"MbhlLowCross", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-lowcross", Types::kInt32, nullptr)},
        {"MbhlMidCross", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-midcross", Types::kInt32, nullptr)},
        {"MbhlLowCompThresh", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-lowcompthresh", Types::kDouble, nullptr)},
        {"MbhlMidCompThresh", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-midcompthresh", Types::kDouble, nullptr)},
        {"MbhlHighCompThresh", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-highcompthresh", Types::kDouble, nullptr)},
        {"MbhlCompMakeUpGain", std::make_tuple(GstElemPropType::kDirect, "mcd-mbhl-compmakeupgain", Types::kDouble, nullptr)},
        {"SoundXAppFrtMcdynLowCross", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-mcdyn-lowcross", Types::kDouble, nullptr)},
        {"SoundXAppFrtMcdynMidCross", std::make_tuple(GstElemPropType::kDirect, "soundx-app-frt-mcdyn-midcross", Types::kDouble, nullptr)}};
    PPTable neuralx_prop_match {
        {"Spkrout", std::make_tuple(GstElemPropType::kDirect, "spkrout", Types::kInt32, std::bind(&MediaPlayerPrivate::PostProcessingStaticPropUpdate, this, adk::mediaplayerlib::kNeuralX , "spkrout", Types::kInt32, _1))},
    };
#ifdef BASEMACHINE_qcs40x
    PPTable melod_prop_match = {
        {"BassManagementEnable", std::make_tuple(GstElemPropType::kPointer, "enable", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "enable", _1, true))},
        {"BassManagementSubWooferOut", std::make_tuple(GstElemPropType::kPointer, "sub_woofer_out", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "sub_woofer_out", _1, true))},
        {"BassManagementSurroundSpeakerLeft", std::make_tuple(GstElemPropType::kPointer, "surr_spk_left", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "surr_spk_left", _1, true))},
        {"BassManagementSurroundSpeakerRight", std::make_tuple(GstElemPropType::kPointer, "surr_spk_right", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "surr_spk_right", _1, true))},
        {"BassManagementSpkSurrHeightLeft", std::make_tuple(GstElemPropType::kPointer, "surr_h_left", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "surr_h_left", _1, true))},
        {"BassManagementSpkSurrHeightRight", std::make_tuple(GstElemPropType::kPointer, "surr_h_right", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "surr_h_right", _1, true))},
        {"BassManagementCornerFreqBassStage1", std::make_tuple(GstElemPropType::kPointer, "freq_stage1", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "freq_stage1", _1, true))},
        {"BassManagementCornerFreqBassStage2", std::make_tuple(GstElemPropType::kPointer, "freq_stage2", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "freq_stage2", _1, true))},
        {"BassManagementLFEGain", std::make_tuple(GstElemPropType::kPointer, "lfe_gain", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "lfe_gain", _1, true))},
        {"BassManagementSUBGain", std::make_tuple(GstElemPropType::kPointer, "sub_gain", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "sub_gain", _1, true))},
        {"BassManagementInputGain", std::make_tuple(GstElemPropType::kPointer, "input_gain", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "input_gain", _1, true))},
        {"BassManagementOutputGain", std::make_tuple(GstElemPropType::kPointer, "output_gain", Types::kVoidptr, std::bind(&MediaPlayerPrivate::BMHelper, this, "output_gain", _1, true))},

        {"DRCEnable", std::make_tuple(GstElemPropType::kPointer, "enable", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DRCHelper, this, "enable", _1, true))},
        {"DRCMode", std::make_tuple(GstElemPropType::kPointer, "mode", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DRCHelper, this, "mode", _1, true))},
        {"DRCRefLevel", std::make_tuple(GstElemPropType::kPointer, "ref_level", Types::kVoidptr, std::bind(&MediaPlayerPrivate::DRCHelper, this, "ref_level", _1, true))},

        {"MatrixEnable", std::make_tuple(GstElemPropType::kPointer, "enable", Types::kVoidptr, std::bind(&MediaPlayerPrivate::MatrixHelper, this, "enable", _1, true))},
        {"MatrixMode", std::make_tuple(GstElemPropType::kPointer, "mode", Types::kVoidptr, std::bind(&MediaPlayerPrivate::MatrixHelper, this, "mode", _1, true))},

        {"AroundProEnable", std::make_tuple(GstElemPropType::kPointer, "enable", Types::kVoidptr, std::bind(&MediaPlayerPrivate::AroundHelper, this, "enable", _1, true))},
        {"AroundProEffect", std::make_tuple(GstElemPropType::kPointer, "effect", Types::kVoidptr, std::bind(&MediaPlayerPrivate::AroundHelper, this, "effect", _1, true))},
        {"AroundProMode", std::make_tuple(GstElemPropType::kPointer, "mode", Types::kVoidptr, std::bind(&MediaPlayerPrivate::AroundHelper, this, "mode", _1, true))},
        /* DSP MeloD properties */
        {"XOverFilterEnable", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "XOverFilterEnable", _1))},
        {"MultiBandLimiterEnable", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "MultiBandLimiterEnable", _1))},
        {"VoicePlusEnable", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "VoicePlusEnable", _1))},
        {"VoicePlusEffectStrength", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "VoicePlusEffectStrength", _1))},
        {"VoicePlusEffectStrengthRange", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "VoicePlusEffectStrengthRange", _1))},
        {"BassPlusEnable", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "BassPlusEnable", _1))},
        {"BassPlusBassContent", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "BassPlusBassContent", _1))},
        {"BassPlusBassContentRange", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "BassPlusBassContentRange", _1))},
        {"BassPlusHarmonicsContent", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "BassPlusHarmonicsContent", _1))},
        {"BassPlusHarmonicsContentRange", std::make_tuple(GstElemPropType::kPointer, "", Types::kVoidptr, std::bind(&MediaPlayerPrivate::ADSPPostProcHelper, this, "BassPlusHarmonicsContentRange", _1))},
        {"Strength", std::make_tuple(GstElemPropType::kDirect, "", Types::kInt32, std::bind(&MediaPlayerPrivate::SetAudioSphereStrength, this, _1))},
    };

    PPTable oar_prop_match = {{"MaxBlockSize", std::make_tuple(GstElemPropType::kDirect, "max-block-size", Types::kUint32, nullptr)}, {"ProcessingBlockSize", std::make_tuple(GstElemPropType::kDirect, "processing-block-size", Types::kUint32, nullptr)}, {"SpeakerBitfield", std::make_tuple(GstElemPropType::kDirect, "speaker-bitfield", Types::kUint32, nullptr)}, {"MaxObjects", std::make_tuple(GstElemPropType::kDirect, "max-objects", Types::kUint32, nullptr)}, {"MaxObjectsWithSize", std::make_tuple(GstElemPropType::kDirect, "max-objects-with-size", Types::kUint32, nullptr)}, {"MaxNumOamdPayloads", std::make_tuple(GstElemPropType::kDirect, "max-num-oamd-payloads", Types::kUint32, nullptr)}, {"MinPeriodMdUpdate", std::make_tuple(GstElemPropType::kDirect, "min-period-md-update", Types::kUint32, nullptr)}, {"BLimiterEnable", std::make_tuple(GstElemPropType::kDirect, "b-limiter-enable", Types::kUint32, nullptr)}, {"BassExtractionMode", std::make_tuple(GstElemPropType::kDirect, "bass-extraction-mode", Types::kInt32, nullptr)}, {"OutbufferType", std::make_tuple(GstElemPropType::kDirect, "outbuffer-type", Types::kUint32, nullptr)}, {"NbElements", std::make_tuple(GstElemPropType::kDirect, "nb-elements", Types::kUint32, nullptr)}, {"Usecase", std::make_tuple(GstElemPropType::kDirect, "usecase", Types::kUint32, nullptr)}, {"OamdEncodeEnable", std::make_tuple(GstElemPropType::kDirect, "oamd-encode-enable", Types::kBool, nullptr)}, {"Upmixenable", std::make_tuple(GstElemPropType::kDirect, "upmixenable", Types::kBool, nullptr)}, {"HeightLrOnWallEnable", std::make_tuple(GstElemPropType::kDirect, "height-lr-on-wall-enable", Types::kBool, nullptr)}, {"EnableLatencySync", std::make_tuple(GstElemPropType::kDirect, "enable-latency-sync", Types::kBool, nullptr)},{"BEnableTapers", std::make_tuple(GstElemPropType::kDirect, "b-enable-tapers", Types::kBool, nullptr)},{"BEnableLwrwDistribution", std::make_tuple(GstElemPropType::kDirect, "b-enable-lwrw-distribution", Types::kBool, nullptr)}};
#endif
    pp_prop_match = {
#ifdef BASEMACHINE_qcs40x
        {std::string(adk::mediaplayerlib::kMelodBin), melod_prop_match},
        {std::string(adk::mediaplayerlib::kOar), oar_prop_match},
#endif
        {std::string(adk::mediaplayerlib::kDap), dap_prop_match},
        {std::string(adk::mediaplayerlib::kSoundx), soundx_prop_match},
        {std::string(adk::mediaplayerlib::kMcdyn), mcdyn_prop_match},
        {std::string(adk::mediaplayerlib::kNeuralX), neuralx_prop_match},
        {std::string(adk::mediaplayerlib::kADspPostProc), adsppostproc_prop_match}};
#endif // MELOD_DOLBY_PP_PLUGINS
}

static uint64_t delayFunctionPulseDirectSrc([[maybe_unused]] GstElement* element) {
    return 1000;
}

static uint64_t delayFunctionIec([[maybe_unused]] GstElement* element) {
    // TODO(jbing): need to have that value for the parser
    // Because of alignement and size difference between IEC and audio frames,
    // the parser must buffer some amount of the packet, i.e. add some amount
    // of delay. Can the amount of buffering/delay fixed?
    // The chosen value assumes that:
    //   1. the IEC frame are 5ms or less
    //   2. and that at most one extra IEC frame is needed to get the full
    //      audio packet, i.e. that the delay is at most one IEC frame.
    // (rbusam) Plugin now, handling the default values.
    guint latency_us = 0;
    g_object_get(G_OBJECT(element), "latency", &latency_us, nullptr);
    return latency_us;
}

static uint64_t delayFunctionPcmDetector([[maybe_unused]] GstElement* element) {
    guint latency_us = 0;
    g_object_get(G_OBJECT(element), "latency", &latency_us, nullptr);
    return latency_us;
}

static uint64_t delayFunctionDsd([[maybe_unused]] GstElement* element) {
    return 60000;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
static uint64_t delayFunctionADspPostProc([[maybe_unused]] GstElement* element) {
    // TODO: As this plugin is generic for all the Snake topology effects, it is
    // needed that the latency property get should also consider the snake topo
    // effect for which the latency is being queried.
    guint latency_us = 0;
    g_object_get(G_OBJECT(element), "latency", &latency_us, nullptr);
    return (uint64_t)latency_us;
}

static uint64_t delayFunctionDdp([[maybe_unused]] GstElement* element,
    MediaPlayerPrivate *priv) {
    guint latency_us = 0;
    g_object_get(G_OBJECT(element), "latency", &latency_us, nullptr);
    return latency_us;
}

static uint64_t delayFunctionMat([[maybe_unused]] GstElement* element) {
    return 600;
}

static uint64_t delayFunctionNeuralX([[maybe_unused]] GstElement* element,
    MediaPlayerPrivate *priv) {
    return priv->neuralx_delay_;
}

static uint64_t delayFunctionThd([[maybe_unused]] GstElement* element) {
    guint latency = 0;
    g_object_get(G_OBJECT(element), "latency", &latency, nullptr);

    guint chosen;
    if (latency == 0) { // For thdec, latency is reported as 0 if it is in bypass mode
        ADK_LOG_DEBUG("THD is in bypass mode");
        chosen = latency;
    } else {
        chosen = std::max(latency, 62878u);
    }
    ADK_LOG_DEBUG("THD latency: got %uus, using %uus", latency, chosen);
    return chosen;
}

static uint64_t delayFunctionDtsx([[maybe_unused]] GstElement* element,
    MediaPlayerPrivate *priv) {
    gdouble dts_latency;
    g_object_get(G_OBJECT(element), "get-dts-decoder-latency", &dts_latency, nullptr);

    dts_latency *= 1000 * 1000;  // Convert from sec to usec

    // TODO(jbing): use reported latency once we get the correct latency data
    // For now, use a min value to gives us 70ms, to match LE1.3 target KPI
    uint64_t latency = std::ceil(std::max(static_cast<double>(priv->dts_delay_), dts_latency));
    ADK_LOG_DEBUG("DTS latency: got %g, using %" PRIu64, dts_latency, latency);
    return latency;
}
#endif
static uint64_t delayFunctionAac([[maybe_unused]] GstElement* element) {
    return 30000;
}
static uint64_t delayFunctionMp3([[maybe_unused]] GstElement* element) {
    return 5000;
}

#ifdef MELOD_DOLBY_PP_PLUGINS
static uint64_t delayFunctionDap([[maybe_unused]] GstElement* element,
    MediaPlayerPrivate *priv) {
    // From experiment, it looks like DAP has ~10.5ms of back buffer (TODO(jbing)
    // measured with Dolby DDP demo clip, so need to check with other formats
    // (both encoding and sample rate/size) and ~1ms of processing).
    //bool is_dap_pass_through;
    guint32 dap_latency = 0;
    //g_object_get(G_OBJECT(element), "pass-through", &is_dap_pass_through, NULL);
    //ADK_LOG_INFO("DAP pass-through value is %d\n", is_dap_pass_through);
    if(priv->is_dap_pass_through_){
        g_print("DAP is PASS THROUGH\n");
        dap_latency = 0;
    } else {
        g_print("DAP is not PASS THROUGH\n");
        if(priv->is_pcm_content_){
            g_print("PCM content\n");
            g_object_get(G_OBJECT(element), "latency", &dap_latency, nullptr);
        } else {
            g_print("Encoded content\n");
            dap_latency = 12000;
        }
    }
    return dap_latency;
}

static uint64_t delayFunctionSoundx([[maybe_unused]] GstElement* element) {
    return 2000;
}

static uint64_t delayFunctionMcdynamics([[maybe_unused]] GstElement* element) {
    return 6000;
}

static uint64_t delayFunctionOar([[maybe_unused]] GstElement* element) {
    // TODO(jbing): input and output timestamps don't match, so this is a
    // manual rough estimation. Re-investigate once we have a better "relative
    // latency" graph
    return 2000;
}
#endif

void MediaPlayerPrivate::InitDelayTables() {
    delay_map_ = {
        {mediaplayerlib::kDsd, delayFunctionDsd},
#ifdef MELOD_DOLBY_PP_PLUGINS
        {mediaplayerlib::kDdp, [this](GstElement* element) {
            return delayFunctionDdp(element, this);
        }},
        {mediaplayerlib::kMat, delayFunctionMat},
        {mediaplayerlib::kTrueHd, delayFunctionThd},
        {mediaplayerlib::kDts, [this](GstElement* element) {
            return delayFunctionDtsx(element, this);
        }},
#endif
        {mediaplayerlib::kAac, delayFunctionAac},
        {mediaplayerlib::kMp3, delayFunctionMp3},

        // Plugins delay functions
        // src and sink strings
        {mediaplayerlib::kPulseSrc, {}},
        {mediaplayerlib::kPulseDirectSrc, delayFunctionPulseDirectSrc},
        {mediaplayerlib::kPulseSink, {}},
        {mediaplayerlib::kPulseDirectSink, {}},
        // Miscellaneous plugins
        {mediaplayerlib::kIecParser, delayFunctionIec},
        {mediaplayerlib::kPcmDetector, delayFunctionPcmDetector},
        {mediaplayerlib::kIdentitySrc, {}},
        {mediaplayerlib::kIdentitySink, {}},
        {mediaplayerlib::kCapsFilter, {}},      // <350-400us
        {mediaplayerlib::kTppOffsetAdder, {}},  // <400-450us
        // Decoder bin element strings
        {mediaplayerlib::kAvdecDsd, delayFunctionDsd},
#ifdef MELOD_DOLBY_PP_PLUGINS
        {mediaplayerlib::kADspPostProc, delayFunctionADspPostProc},
        {mediaplayerlib::kDdpDecoder, [this](GstElement* element) {
            return delayFunctionDdp(element, this);
        }},
        {mediaplayerlib::kMatDecoder, delayFunctionMat},
        {mediaplayerlib::kTrueHdDecoder, delayFunctionThd},
        {mediaplayerlib::kDtsxDecoder, [this](GstElement* element) {
            return delayFunctionDtsx(element, this);
        }},
        {mediaplayerlib::kNeuralX, [this](GstElement* element) {
            return delayFunctionNeuralX(element, this);
        }},
        {mediaplayerlib::kOar, delayFunctionOar},
#endif
        {mediaplayerlib::kAacDecoder, delayFunctionAac},
        {mediaplayerlib::kMp3Decoder, delayFunctionMp3},
        {mediaplayerlib::kAudioResampler, {}},  // no latency to speak of
        {mediaplayerlib::kAudioResamplerPassthrough, {}},
#ifdef MELOD_DOLBY_PP_PLUGINS
        {mediaplayerlib::kDap, [this](GstElement* element) {
            return delayFunctionDap(element, this);
        }},
        {mediaplayerlib::kDatDownmix, {}},      // no latency to speak of
        {mediaplayerlib::kDatDownmixPassthrough, {}},
        {mediaplayerlib::kSoundx, delayFunctionSoundx},
        {mediaplayerlib::kMcdyn, delayFunctionMcdynamics},
#ifdef BASEMACHINE_qcs40x
        {mediaplayerlib::kMelodMultibandDrc, {}},  // <100us
        {mediaplayerlib::kMelodAudioConvDrc, {}},  // <400us
#endif
#endif //MELOD_DOLBY_PP_PLUGINS
    };
}

#ifdef MELOD_DOLBY_PP_PLUGINS
void MediaPlayerPrivate::DapPropInitialize() {
     /* initialize everything to '0' */
     memset(&dap_props, 0, sizeof(dap_dbus_handle));

    /* set default values*/
    dap_props.dynamic_params.b_vlamp = false;
    dap_props.static_params.virt_mode = DATMOS_VIRT_SPEAKER;
    dap_props.static_params.front_angle = 15;
    dap_props.static_params.height_angle = 15;
    dap_props.static_params.rear_height_angle = 0;
    dap_props.static_params.surr_angle = 30;
    dap_props.static_params.rear_surr_angle = 0;
    dap_props.static_params.virt_dedicated_center_enable = false;
    dap_props.dynamic_params.mode = DATMOS_DAP_OFF;

    dap_props.dynamic_params.b_height_filter = true;
    dap_props.static_params.speakers = 1039;
    dap_props.static_params.updated_speakers = 0;
    dap_props.static_params.is_speakers_updated = false;
    dap_props.static_params.b_bass_extraction_enable = true;
    dap_props.static_params.bass_cutoff = 200;
    dap_props.static_params.bass_lfe_gain = 0;
    dap_props.static_params.xml_file_set = false;
    dap_props.static_params.xml_file_success = false;
    dap_props.static_params.endpoint_name_set = false;
    dap_props.static_params.endpoint_name_success = false;
    //dap_props.static_params.xml_file_name = "";
    //dap_props.static_params.endpoint_name = "";
    //strlcpy(dap_props.static_params.xml_file_name, "", MAX_XML_FILE_NAME_LENGTH);
    //strlcpy(dap_props.static_params.endpoint_name, "", MAX_ENDPOINT_NAME_LENGTH);
    dap_props.dynamic_params.b_media_intelligence = false;

    dap_props.dynamic_params.surround_boost = 0;
    dap_props.dynamic_params.volume_leveler_en = 0;
    dap_props.dynamic_params.volume_leveler_amount = 7;
    dap_props.dynamic_params.volume_leveler_in_target = QAP_DAP_LEVELER_IN_TARGET_DOLBY;
    dap_props.dynamic_params.volume_leveler_out_target = QAP_DAP_LEVELER_OUT_TARGET_DOLBY_NO_AMP;
    dap_props.dynamic_params.b_volume_modeler = 0;
    dap_props.dynamic_params.vmcal = 0.0;
    dap_props.dynamic_params.intelligent_equalizer_en = 0;
    dap_props.dynamic_params.intelligent_equalizer_amount = 0;
    dap_props.dynamic_params.b_dialog_enhancer = 0;
    dap_props.dynamic_params.dialog_enhancer_amount = 0;
    dap_props.dynamic_params.dialog_enhancer_ducking = 0;
    dap_props.dynamic_params.b_surroundmode = true;
    dap_props.dynamic_params.b_surroundcenterspread = false;
    dap_props.dynamic_params.b_bass_enhancement_enable = false;
    dap_props.dynamic_params.bass_enhancement_boost = 0;
    dap_props.dynamic_params.bass_enhancement_cutoff_freq = 0;
    dap_props.dynamic_params.bass_enhancement_width = 0;
    dap_props.dynamic_params.vol_max_boost = QAP_DAP_CPDP_VOLMAX_BOOST_MIN;
    dap_props.dynamic_params.pregain = QAP_DAP_CPDP_PREGAIN_DEFAULT;
    dap_props.dynamic_params.post_gain = QAP_DAP_CPDP_POSTGAIN_DEFAULT;
    dap_props.dynamic_params.system_gain = QAP_DAP_CPDP_SYSTEM_GAIN_DEFAULT;
    dap_props.dynamic_params.volume_cal_boost = QAP_DAP_CPDP_CALIBRATION_BOOST_DEFAULT;
    dap_props.dynamic_params.ch_gains_front = 0;
    dap_props.dynamic_params.ch_gains_center = 0;
    dap_props.dynamic_params.ch_gains_lfe = 0;
    dap_props.dynamic_params.ch_gains_surround = 0;
    dap_props.dynamic_params.ch_gains_height = 0;
    dap_props.dynamic_params.ch_gains_rear_surround = 0;
    dap_props.dynamic_params.ch_gains_rear_height = 0;
    dap_props.dynamic_params.mi_vol_leveler_en = 0;
    dap_props.dynamic_params.mi_ieq_en = 0;
    dap_props.dynamic_params.mi_dialog_enhancer_en = 0;
    dap_props.dynamic_params.mi_surround_boost_en = 1;
    dap_props.dynamic_params.audio_regulator_en = 0;
    dap_props.dynamic_params.audio_regulator_relaxation_amount = QAP_DAP_CPDP_REGULATOR_RELAXATION_AMOUNT_DEFAULT;
    dap_props.dynamic_params.audio_regulator_speaker_dist_en = 0;
    dap_props.dynamic_params.audio_regulator_timbre_preservation = QAP_DAP_CPDP_REGULATOR_TP_AMOUNT_DEFAULT;
    dap_props.dynamic_params.active_mix_enable = 0;
}

void MediaPlayerPrivate::MelodPropInitialize() {

    //Note : The below default values are expected to be same as the
    //       corresponding db's default values. so if the default value in
    //       db changes, then would have to change it here as well

    //update the default values of melod props
    am_melod_props_.bass_management.enable = 0;
    am_melod_props_.bass_management.sub_woofer_out = false;
    am_melod_props_.bass_management.surround_speaker_left = "no";
    am_melod_props_.bass_management.surround_speaker_right = "no";
    am_melod_props_.bass_management.spk_surr_height_left = false;
    am_melod_props_.bass_management.spk_surr_height_right = false;
    am_melod_props_.bass_management.corner_freq_bass_stage1 = 100;
    am_melod_props_.bass_management.corner_freq_bass_stage2 = 250;
    am_melod_props_.bass_management.lfe_gain = 424433723; //0x194c583b
    am_melod_props_.bass_management.sub_gain = 134217728; //0x8000000
    am_melod_props_.bass_management.input_gain = 8388608; //0x800000
    am_melod_props_.bass_management.output_gain = 8388608; //0x800000

    am_melod_props_.drc.enable = 1;
    am_melod_props_.drc.mode = "night_plus";
    am_melod_props_.drc.ref_level = -25;

    am_melod_props_.matrix.enable = 1;
    am_melod_props_.matrix.mode = "movie";

    am_melod_props_.around_pro.enable = 1;
    am_melod_props_.around_pro.effect = 66;
    am_melod_props_.around_pro.mode = "movie";
}
#endif

void MediaPlayerPrivate::InitDecPropMatchTables() {
    using std::placeholders::_1;
    using std::placeholders::_2;
    // For better readability, every entry of DTable, is intentionally arranged as follows:
    // Line 1: <Dbus property name>
    // Line 2: <property name, property type>
    // Line 3: <get API, if any>
    // Line 4: <set API, if any>
    DTable ddp_prop_match = {
    };

    DTable mat_prop_match = {
    };

    DTable thd_prop_match = {
    };

    DTable dtsx_prop_match = {
        {"spkrout",
            std::make_tuple("spkrout", Types::kInt32,
            nullptr,
            std::bind(&MediaPlayerPrivate::DecoderStaticPropUpdate, this, decoder_t::DTSX, "spkrout", Types::kInt32, _1, _2))
        }
    };

    DTable dtsx_pro_prop_match = {
    };

    DTable pcm_prop_match = {
    };

    DTable dsd_prop_match = {
    };

    DTable idec_prop_match = {
        {"DecSamplFreq",
            std::make_tuple("DecSamplFreq", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetIDECDecSamplFreq, this, _1, _2),
            nullptr)
        },
        {"OutputSamplingFrequency",
            std::make_tuple("OutputSamplingFrequency", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetIDECOutputSamplingFrequency, this, _1, _2),
            nullptr)
        },
        {"DecChConfig",
            std::make_tuple("DecChConfig", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetIDECDecChConfig, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetIDECDecChConfig, this, _1, _2))
        },
#ifdef MELOD_DOLBY_PP_PLUGINS
        {"DolbyDirectDecodingEn",
            std::make_tuple("DolbyDirectDecodingEn", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetIDECDolbyDirectDecodingEn, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetIDECDolbyDirectDecodingEn, this, _1, _2))
        },
        {"MatTuningMode",
            std::make_tuple("MatTuningMode", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetMatTuningMode, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetMatTuningMode, this, _1, _2))
        },
#endif
        {"DetectedFormat",
            std::make_tuple("DetectedFormat", Types::kStr,
            std::bind(&MediaPlayerPrivate::GetDetectedFormat, this, _1, _2),
            nullptr)
        },
        {"SamplingRate",
            std::make_tuple("SamplingRate", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetIDECSamplingRate, this, _1, _2),
            nullptr)
        },
        {"ChConfig",
            std::make_tuple("ChConfig", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetIDECChConfig, this, _1, _2),
            nullptr)
        },
        {"DsdType",
            std::make_tuple("DsdType", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetIDECDsdType, this, _1, _2),
            nullptr)
        },
#ifdef MELOD_DOLBY_PP_PLUGINS
        {"DtsxProblindparma",
            std::make_tuple("DtsxProblindparma", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDtsxProblindparma, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetDtsxProblindparma, this, _1, _2))
        },
        {"DtsxProdirectmode",
            std::make_tuple("DtsxProdirectmode", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDtsxProdirectmode, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetDtsxProdirectmode, this, _1, _2))
        },
        {"DolbyGraph",
            std::make_tuple("DolbyGraph", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetIDECDolbyGraph, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetIDECDolbyGraph, this, _1, _2))
        },
#endif
        {"PcmSamplingRate",
            std::make_tuple("PcmSamplingRate", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetPcmSamplingRate, this, _1, _2),
            nullptr)
        },
        {"PcmChConfig",
            std::make_tuple("PcmChConfig", Types::kStr,
            std::bind(&MediaPlayerPrivate::GetPcmChConfig, this, _1, _2),
            nullptr)
        },
        {"EnforcePCM",
            std::make_tuple("EnforcePCM", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetIDECEnforcePCM, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetIDECEnforcePCM, this, _1, _2))
        },
        {"UnknownPCMSampleCount",
            std::make_tuple("UnknownPCMSampleCount", Types::kUint32,
            nullptr,
            std::bind(&MediaPlayerPrivate::SetUnknownPCMSampleCount, this, _1, _2))
        },
        {"DecRestart",
            std::make_tuple("DecRestart", Types::kStr,
            nullptr,
            std::bind(&MediaPlayerPrivate::IDECDecRestart, this, _1, _2))
        },
        {"DSDPath",
            std::make_tuple("DSDPath", Types::kStr,
            nullptr,
            std::bind(&MediaPlayerPrivate::IDECDSDPath, this, _1, _2))
        },
#ifdef DUALMONO_ENABLED
        {"DualMonoChannelMode",
            std::make_tuple("DualMonoChannelMode", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetIDECDualMonoChannelMode, this, _1, _2),
            std::bind(&MediaPlayerPrivate::SetIDECDualMonoChannelMode, this, _1, _2))
        }
#endif /* DUALMONO_ENABLED */
    };
#ifdef MELOD_DOLBY_PP_PLUGINS
    dec_prop_match[decoder_t::DDP] = ddp_prop_match;
    dec_prop_match[decoder_t::MAT] = mat_prop_match;
    dec_prop_match[decoder_t::THD] = thd_prop_match;
    dec_prop_match[decoder_t::DTSX] = dtsx_prop_match;
    dec_prop_match[decoder_t::DTSX_PRO] = dtsx_pro_prop_match;
#endif
    dec_prop_match[decoder_t::PCM] = pcm_prop_match;
    dec_prop_match[decoder_t::DSD] = dsd_prop_match;
    dec_prop_match[decoder_t::IDEC] = idec_prop_match;
}

void MediaPlayerPrivate::SetPropertiesFromDB() {
    ADK_LOG_INFO(LOGTAG " %s", __func__);
#ifdef MELOD_DOLBY_PP_PLUGINS
    bool value_bool;

    // Get dtsx imax disabled flag
    if (config_->Read(&value_bool, adk::mediaplayerlib::kDtsDisableImax)) {
        if (value_bool) {
            dtsdecprops_.dts_disable_imax_ = 1;
        } else {
            dtsdecprops_.dts_disable_imax_ = 0;
        }
        ADK_LOG_INFO(LOGTAG " Read dts disable imax key - %s from DB, value is : %d\n",
            adk::mediaplayerlib::kDtsDisableImax, dtsdecprops_.dts_disable_imax_);
    } else {
        ADK_LOG_ERROR(LOGTAG " Unable to read dts disable imax key - %s from DB, value is : %d\n",
            adk::mediaplayerlib::kDtsDisableImax, dtsdecprops_.dts_disable_imax_);
    }

    int value_int;
    // Get ddp decoder delay
    if (config_->Read(&value_int, adk::mediaplayerlib::kDdpDelay)) {
        ddp_delay_ = static_cast<uint64_t>(value_int);
        ADK_LOG_INFO(LOGTAG " Read ddp delay (key - %s) from DB, value is : %" PRIu64,
            adk::mediaplayerlib::kDdpDelay, ddp_delay_);
    } else {
        ddp_delay_ = 8000;
        ADK_LOG_ERROR(LOGTAG " Unable to read ddp delay (key - %s) from DB, value is : %" PRIu64,
            adk::mediaplayerlib::kDdpDelay, ddp_delay_);
    }
    // Get dts decoder delay
    if (config_->Read(&value_int, adk::mediaplayerlib::kDtsDelay)) {
        dts_delay_ = static_cast<uint64_t>(value_int);
        ADK_LOG_INFO(LOGTAG " Read dts delay (key - %s) from DB, value is : %" PRIu64,
            adk::mediaplayerlib::kDtsDelay, dts_delay_);
    } else {
        dts_delay_ = 35739;
        ADK_LOG_ERROR(LOGTAG " Unable to read dts delay (key - %s) from DB, value is : %" PRIu64,
            adk::mediaplayerlib::kDtsDelay, dts_delay_);
    }
    // Get neuralx processing delay
    if (config_->Read(&value_int, adk::mediaplayerlib::kNeuralxDelay)) {
        neuralx_delay_ = static_cast<uint64_t>(value_int);
        ADK_LOG_INFO(LOGTAG " Read neuralx delay (key - %s) from DB, value is : %" PRIu64,
            adk::mediaplayerlib::kNeuralxDelay, neuralx_delay_);
    } else {
        neuralx_delay_ = 5000;
        ADK_LOG_ERROR(LOGTAG " Unable to neuralx delay (key - %s) from DB, default value is : %" PRIu64,
            adk::mediaplayerlib::kNeuralxDelay, neuralx_delay_);
    }
#endif
}

void MediaPlayerPrivate::InitDbusPPInfo() {
    using std::placeholders::_1;
    using std::placeholders::_2;
    // For better readability, every entry of DTable, is intentionally arranged as follows:
    // Line 1: <Dbus property name>
    // Line 2: <property name, property type>
    // Line 3: <get API, if any>
    // Line 4: <set API, if any>
    DTable dap_prop_match = {
        {"Mode",
            std::make_tuple("dap-profile", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"SpeakerPresenceMask",
            std::make_tuple("", Types::kUint64,
            std::bind(&MediaPlayerPrivate::GetDapSpeakerPresenceMask, this, _1, _2),
            nullptr)
        },
        {"VirtualizationMode",
            std::make_tuple("virtualizer-enable", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"FrontSpeakerAngle",
            std::make_tuple("virtualizer", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetDapVirtualizerProp, this, "FrontSpeakerAngle", _1, _2),
            nullptr)
        },
        {"SurroundSpeakerAngle",
            std::make_tuple("virtualizer", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetDapVirtualizerProp, this, "SurroundSpeakerAngle", _1, _2),
            nullptr)
        },
        {"RearSurroundSpeaker",
            std::make_tuple("virtualizer", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetDapVirtualizerProp, this, "RearSurroundSpeaker", _1, _2),
            nullptr)
        },
        {"HeightSpeakerAngle",
            std::make_tuple("virtualizer", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetDapVirtualizerProp, this, "HeightSpeakerAngle", _1, _2),
            nullptr)
        },
        {"RearHeightSpeakerAngle",
            std::make_tuple("virtualizer", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetDapVirtualizerProp, this, "RearHeightSpeakerAngle", _1, _2),
            nullptr)
        },
        {"HeightFilterEn",
            std::make_tuple("", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDapHeightFilterEn, this, _1, _2),
            nullptr)
        },
        {"VolLevelerEnable",
            std::make_tuple("volume-leveler", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDapVolumeLevelerProp, this, "VolLevelerEnable", _1, _2),
            nullptr)
        },
        {"VolLevelerAmount",
            std::make_tuple("volume-leveler", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapVolumeLevelerProp, this, "VolLevelerAmount", _1, _2),
            nullptr)
        },
        {"VolLevelerInTarget",
            std::make_tuple("volume-leveler", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapVolumeLevelerProp, this, "VolLevelerInTarget", _1, _2),
            nullptr)
        },
        {"VolLevelerOutTarget",
            std::make_tuple("volume-leveler", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapVolumeLevelerProp, this, "VolLevelerOutTarget", _1, _2),
            nullptr)
        },
        {"UpmixEnable",
            std::make_tuple("surround-decoder-enable", Types::kBool,
            nullptr,
            nullptr)
        },
        {"Vmcal",
            std::make_tuple("volume-modeler-calibration", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapVmcal, this, _1, _2),
            nullptr)
        },
        {"XmlFile",
            std::make_tuple("xml-file-location", Types::kStr,
            nullptr,
            nullptr)
        },
        {"IntelligentEqEnable",
            std::make_tuple("intelligent-equilizer", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapIntelligentEquilizerProp, this, "IntelligentEqEnable", _1, _2),
            nullptr)
        },
        {"IntelligentEqAmount",
            std::make_tuple("intelligent-equilizer", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapIntelligentEquilizerProp, this, "IntelligentEqAmount", _1, _2),
            nullptr)
        },
        {"DialogueEnhancerEnable",
            std::make_tuple("dialog-enhancer", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDapDialogEnhancerProp, this, "DialogueEnhancerEnable", _1, _2),
            nullptr)
        },
        {"DialogueEnhancerAmount",
            std::make_tuple("dialog-enhancer", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapDialogEnhancerProp, this, "DialogueEnhancerAmount", _1, _2),
            nullptr)
        },
        {"DialogueEnhancerDucking",
            std::make_tuple("dialog-enhancer", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapDialogEnhancerProp, this, "DialogueEnhancerDucking", _1, _2),
            nullptr)
        },
        {"SurroundBoost",
            std::make_tuple("surround-boost", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"CenterSpread",
            std::make_tuple("surround-decoder-center-spreading-enable", Types::kBool,
            nullptr,
            nullptr)
        },
        {"DialogEnhancerEnable",
            std::make_tuple("media-intelligence", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapMediaIntelligenceProp, this, "DialogEnhancerEnable", _1, _2),
            nullptr)
        },
        {"MiVolLevelerEnable",
            std::make_tuple("media-intelligence", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapMediaIntelligenceProp, this, "MiVolLevelerEnable", _1, _2),
            nullptr)
        },
        {"IntEqEnable",
            std::make_tuple("media-intelligence", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapMediaIntelligenceProp, this, "IntEqEnable", _1, _2),
            nullptr)
        },
        {"SurroundCompressorEnable",
            std::make_tuple("media-intelligence", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapMediaIntelligenceProp, this, "SurroundCompressorEnable", _1, _2),
            nullptr)
        },
        {"VolumeModelerEnable",
            std::make_tuple("volume-modeler-enable", Types::kBool,
            nullptr,
            nullptr)
        },
        {"VolumeMaxBoost",
            std::make_tuple("volume-boost", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"BassExtractionEnable",
            std::make_tuple("bass-extraction-enable", Types::kBool,
            nullptr,
            nullptr)
        },
        {"BassLfeGain",
            std::make_tuple("bass-extraction-lfe-gain", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"BassCutoffFreq",
            std::make_tuple("bass-extraction-cutoff-freq", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"BassEnhancementEnable",
            std::make_tuple("bass-enhancer", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDapBassEnhancerProp, this, "BassEnhancementEnable", _1, _2),
            nullptr)
        },
        {"BassEnhancementBoost",
            std::make_tuple("bass-enhancer", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapBassEnhancerProp, this, "BassEnhancementBoost", _1, _2),
            nullptr)
        },
        {"BassEnhancementCutoffFreq",
            std::make_tuple("bass-enhancer", Types::kUint32,
            std::bind(&MediaPlayerPrivate::GetDapBassEnhancerProp, this, "BassEnhancementCutoffFreq", _1, _2),
            nullptr)
        },
        {"BassEnhancementWidth",
            std::make_tuple("bass-enhancer", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapBassEnhancerProp, this, "BassEnhancementWidth", _1, _2),
            nullptr)
        },
        {"PreGain",
            std::make_tuple("pregain", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"PostGain",
            std::make_tuple("post-gain", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"SystemGain",
            std::make_tuple("system-gain", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"CalibrationBoost",
            std::make_tuple("calibration-boost", Types::kInt32,
            nullptr,
            nullptr)
        },
        {"AudioRegulatorEnable",
            std::make_tuple("audio-regulator", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapAudioRegulatorProp, this, "AudioRegulatorEnable", _1, _2),
            nullptr)
        },
        {"RegulatorSpeakerDistortionEnable",
            std::make_tuple("audio-regulator", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapAudioRegulatorProp, this, "RegulatorSpeakerDistortionEnable", _1, _2),
            nullptr)
        },
        {"RegulatorRelaxationAmount",
            std::make_tuple("audio-regulator", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapAudioRegulatorProp, this, "RegulatorRelaxationAmount", _1, _2),
            nullptr)
        },
        {"RegulatorTimbrePreservation",
            std::make_tuple("audio-regulator", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapAudioRegulatorProp, this, "RegulatorTimbrePreservation", _1, _2),
            nullptr)
        },
        {"VlampEn",
            std::make_tuple("", Types::kInt32,
            std::bind(&MediaPlayerPrivate::GetDapVlampEnProp, this, _1, _2),
            nullptr)
        },
        {"EndpointName",
            std::make_tuple("xml-endpoint", Types::kStr,
            nullptr,
            nullptr)
        },
        {"MediaIntelligenceEnable",
            std::make_tuple("disable-mi-process", Types::kBool,
            nullptr,
            nullptr)
        },
        {"VirtDedCenterEnable",
            std::make_tuple("virtualizer", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDapVirtualizerProp, this, "VirtDedCenterEnable", _1, _2),
            nullptr)
        },
        {"ProcessChannelGains",
            std::make_tuple("process-channel-gains", Types::kStr,
            std::bind(&MediaPlayerPrivate::GetDapProcessChannelGainsProp, this, _1, _2),
            nullptr)
        },
        {"ActiveMixEnable",
            std::make_tuple("active_mix_enable", Types::kBool,
            nullptr,
            nullptr)
        },
        {"DlbMusicAppEn",
            std::make_tuple("", Types::kBool,
            std::bind(&MediaPlayerPrivate::GetDapDlbMusicAppEn, this, _1, _2),
            nullptr)
        },
    };

    //sd-bus vtables for properties that adk-mediaplayer-lib is exposing on Dbus
    static const sd_bus_vtable dap_dbus_vtable[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_PROPERTY("Mode", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("SpeakerPresenceMask", "t",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VirtualizationMode", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("FrontSpeakerAngle", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("SurroundSpeakerAngle", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("RearSurroundSpeaker", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("HeightSpeakerAngle", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("RearHeightSpeakerAngle", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("HeightFilterEn", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VolLevelerEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VolLevelerAmount", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VolLevelerInTarget", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VolLevelerOutTarget", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("UpmixEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("Vmcal", "d",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("XmlFile", "s",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("IntelligentEqEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("IntelligentEqAmount", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("DialogueEnhancerEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("DialogueEnhancerAmount", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("DialogueEnhancerDucking", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("SurroundBoost", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("CenterSpread", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("DialogEnhancerEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("MiVolLevelerEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("IntEqEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("SurroundCompressorEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VolumeModelerEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VolumeMaxBoost", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassExtractionEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassLfeGain", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassCutoffFreq", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassEnhancementEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassEnhancementBoost", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassEnhancementCutoffFreq", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("BassEnhancementWidth", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("PreGain", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("PostGain", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("SystemGain", "i",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("CalibrationBoost", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("AudioRegulatorEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("RegulatorSpeakerDistortionEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("RegulatorRelaxationAmount", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("RegulatorTimbrePreservation", "y",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VlampEn", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("EndpointName", "s",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("MediaIntelligenceEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("VirtDedCenterEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("ProcessChannelGains", "s",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("ActiveMixEnable", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_PROPERTY("DlbMusicAppEn", "b",
        MediaPlayerPrivate::pp_get_property, 0, 0),
    SD_BUS_VTABLE_END};

    dbus_info_for_pp = {
        {std::string(adk::mediaplayerlib::kDap), std::make_tuple(dap_dbus_vtable, std::string(adk::mediaplayerlib::kDap), dap_prop_match)}
    };
}

}  // namespace adk
