/*
 * Copyright 2026 the dolby_aidl_port contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Independent implementation written from docs/PROTOCOL_SPEC.md (parameter id table only).
 */
package com.dolby.daxservice;

import java.util.HashMap;
import java.util.Map;

/** DAP parameter ids used on the DolbyAudioEffect "DsParams" channel. */
public enum DsParams {
    DolbyHeadphoneVirtualizerControl(101),
    DolbyVirtualSpeakerVirtualizerControl(102),
    DolbyVolumeLevelerEnable(103),
    IntelligentEqualizerPreset(104),
    DialogEnhancementEnable(105),
    GraphicEqualizerEnable(106),
    IntelligentEqualizerAmount(107),
    DialogEnhancementAmount(108),
    DialogEnhancementDucking(109),
    GraphicEqualizerBandGains(110),
    BassEnable(111);

    /** Short names, index = paramId - 100. */
    public static final String[] DAP2_PARAM_NAMES = {
        "null", "vdhe", "vspe", "dvle", "ieid", "deon", "geon", "iea", "dea", "ded", "gebg", "beon"
    };

    /** paramId -> number of int32 values returned by a get. Ids not listed use length 1. */
    public static final Map<Integer, Integer> kParamToLen = new HashMap<Integer, Integer>();
    static {
        kParamToLen.put(110, 20); // GraphicEqualizerBandGains: 20 bands
    }

    private final int mId;

    private DsParams(int id) {
        mId = id;
    }

    public int toInt() {
        return mId;
    }

    @Override
    public String toString() {
        return DAP2_PARAM_NAMES[mId - 100];
    }
}
