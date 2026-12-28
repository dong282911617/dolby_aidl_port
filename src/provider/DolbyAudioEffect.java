/*
 * Copyright 2026 the dolby_aidl_port contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Independent implementation written from docs/PROTOCOL_SPEC.md (data formats and
 * behaviour only). It uses only the public android.media.audiofx.AudioEffect API
 * plus android.os.SystemProperties via reflection.
 */
package com.dolby.daxservice;

import android.media.audiofx.AudioEffect;
import android.util.Log;

import java.io.UnsupportedEncodingException;
import java.lang.reflect.Method;
import java.util.UUID;

public class DolbyAudioEffect extends AudioEffect {
    private static final String TAG = "DolbyAudioEffect";

    // Effect type UUID depends on ro.dolby.mod_uuid.
    public static final UUID EFFECT_TYPE_DOLBY_AUDIO_PROCESSING =
            UUID.fromString("true".equals(sysProp("ro.dolby.mod_uuid", "false"))
                    ? "9d4921da-8225-4f29-aefa-5f7279756b69"
                    : "9d4921da-8225-4f29-aefa-39537a04bcaa");

    // Command words / keys (PROTOCOL_SPEC.md section 7).
    private static final int CMD_SET = 5;
    private static final int KEY_DSON = 0;
    private static final int KEY_PROFILE = 0x0a000000;
    private static final int KEY_NUM_PROFILES = 0x03000000;
    private static final int KEY_MONO = 0x0d000000;
    private static final int KEY_RESET_PROFILE = 0x0c000000;
    private static final int DAP_SET_HEAD = 0x01000000;

    private int mSessionId;
    private int mNumOfProfiles = 2;

    public DolbyAudioEffect(int priority, int audioSession) {
        super(EFFECT_TYPE_DOLBY_AUDIO_PROCESSING, EFFECT_TYPE_NULL, priority, audioSession);
        mSessionId = audioSession;
        mNumOfProfiles = 2;
    }

    // ---------------------------------------------------------------- helpers

    private static String sysProp(String key, String def) {
        try {
            Class<?> c = Class.forName("android.os.SystemProperties");
            Method m = c.getMethod("get", String.class, String.class);
            return (String) m.invoke(null, key, def);
        } catch (Throwable t) {
            return def;
        }
    }

    private static void putInt(byte[] b, int off, int v) {
        b[off] = (byte) v;
        b[off + 1] = (byte) (v >>> 8);
        b[off + 2] = (byte) (v >>> 16);
        b[off + 3] = (byte) (v >>> 24);
    }

    private static int getInt(byte[] b, int off) {
        return (b[off] & 0xff) | ((b[off + 1] & 0xff) << 8)
                | ((b[off + 2] & 0xff) << 16) | ((b[off + 3] & 0xff) << 24);
    }

    private void checkReturnValue(int rc) {
        if (rc >= 0) return;
        if (rc == -5) throw new UnsupportedOperationException("DolbyAudioEffect: invalid parameter operation");
        if (rc == -4) throw new IllegalArgumentException("DolbyAudioEffect: bad parameter value");
        throw new RuntimeException("DolbyAudioEffect: set/get parameter error: " + rc);
    }

    private void checkProfile(int profile) {
        if (profile < 0 || profile >= mNumOfProfiles) {
            Log.e(TAG, "invalid profile " + profile);
            throw new IllegalArgumentException();
        }
    }

    protected int setIntParam(int param, int value) {
        byte[] buf = new byte[12];
        putInt(buf, 0, param);
        putInt(buf, 4, 1);
        putInt(buf, 8, value);
        checkReturnValue(setParameter(CMD_SET, buf));
        return 0;
    }

    protected int setBoolParam(int param, boolean value) {
        return setIntParam(param, value ? 1 : 0);
    }

    protected int getIntParam(int param) {
        byte[] buf = new byte[12];
        putInt(buf, 0, param);
        checkReturnValue(getParameter(param + CMD_SET, buf));
        return getInt(buf, 0);
    }

    protected boolean getBoolParam(int param) {
        return getIntParam(param) > 0;
    }

    // ------------------------------------------------------- DAP parameter channel

    public synchronized void setDapParameter(int profile, int param, int[] values) {
        checkProfile(profile);
        if (isMonoSpeaker() && param == DsParams.DolbyVirtualSpeakerVirtualizerControl.toInt()) {
            throw new UnsupportedOperationException();
        }
        byte[] buf = new byte[(values.length + 4) * 4];
        putInt(buf, 0, DAP_SET_HEAD);
        putInt(buf, 4, values.length + 1);
        putInt(buf, 8, profile);
        putInt(buf, 12, param);
        for (int i = 0; i < values.length; i++) putInt(buf, 16 + 4 * i, values[i]);
        checkReturnValue(setParameter(CMD_SET, buf));
    }

    public synchronized void setDapParameter(int param, int[] values) {
        setDapParameter(getProfile(), param, values);
    }

    public int[] getDapParameter(int profile, int param) {
        checkProfile(profile);
        Integer l = DsParams.kParamToLen.get(param);
        int len = (l == null) ? 1 : l.intValue();
        byte[] buf = new byte[(len + 2) * 4];
        int cmd = (param << 16) + 0x01000005 + (profile << 8);
        checkReturnValue(getParameter(cmd, buf));
        int[] out = new int[len];
        for (int i = 0; i < len; i++) out[i] = getInt(buf, 4 * i);
        return out;
    }

    public int[] getDapParameter(int param) {
        return getDapParameter(getProfile(), param);
    }

    // ------------------------------------------------------------- on / profiles

    public void setDsOn(boolean on) {
        setBoolParam(KEY_DSON, on);
        if (!"true".equals(sysProp("ro.dolby.music_stream", "false"))) {
            super.setEnabled(on);
        }
    }

    public boolean getDsOn() {
        return getBoolParam(KEY_DSON);
    }

    public int getProfile() {
        return getIntParam(KEY_PROFILE);
    }

    public void setProfile(int profile) {
        checkProfile(profile);
        setIntParam(KEY_PROFILE, profile);
    }

    public int getNumOfProfiles() {
        return getIntParam(KEY_NUM_PROFILES);
    }

    public boolean isMonoSpeaker() {
        return getBoolParam(KEY_MONO);
    }

    public String getProfileName(int profile) throws UnsupportedEncodingException {
        checkProfile(profile);
        byte[] lenBuf = new byte[4];
        checkReturnValue(getParameter((profile << 16) + 7, lenBuf));
        int len = getInt(lenBuf, 0);
        byte[] buf = new byte[((len + 4) >> 2) * 4];
        checkReturnValue(getParameter((profile << 16) + 6, buf));
        // Matches the reference behaviour: convert the whole buffer, keep the first whitespace-separated token.
        return new String(buf, "UTF-8").split("\\s+")[0];
    }

    // ------------------------------------------------------- feature accessors

    public void setIeqPreset(int profile, int preset) {
        if (preset < 0 || preset > 3) throw new IllegalArgumentException();
        // Note: the profile argument is intentionally not used; the current profile is addressed.
        setDapParameter(DsParams.IntelligentEqualizerPreset.toInt(), new int[] { preset });
    }

    public int getIeqPreset() {
        return getDapParameter(DsParams.IntelligentEqualizerPreset.toInt())[0];
    }

    public int getIeqPreset(int profile) {
        return getDapParameter(profile, DsParams.IntelligentEqualizerPreset.toInt())[0];
    }

    public void setDialogEnhancerEnabled(int profile, boolean value) {
        setDapParameter(profile, DsParams.DialogEnhancementEnable.toInt(), new int[] { value ? 1 : 0 });
    }

    public void setDialogEnhancerAmount(int profile, int amount) {
        if (amount < 0 || amount > 16) throw new IllegalArgumentException();
        setDapParameter(profile, DsParams.DialogEnhancementAmount.toInt(), new int[] { amount });
    }

    public boolean getDialogEnhancerEnabled() {
        return getDapParameter(DsParams.DialogEnhancementEnable.toInt())[0] != 0;
    }

    public boolean getDialogEnhancerEnabled(int profile) {
        return getDapParameter(profile, DsParams.DialogEnhancementEnable.toInt())[0] != 0;
    }

    public int getDialogEnhancerAmount(int profile) {
        return getDapParameter(profile, DsParams.DialogEnhancementAmount.toInt())[0];
    }

    public void setHeadphoneVirtualizerEnabled(int profile, boolean value) {
        setDapParameter(profile, DsParams.DolbyHeadphoneVirtualizerControl.toInt(), new int[] { value ? 1 : 0 });
    }

    public boolean getHeadphoneVirtualizerEnabled() {
        return getDapParameter(DsParams.DolbyHeadphoneVirtualizerControl.toInt())[0] != 0;
    }

    public boolean getHeadphoneVirtualizerEnabled(int profile) {
        return getDapParameter(profile, DsParams.DolbyHeadphoneVirtualizerControl.toInt())[0] != 0;
    }

    public void setSpeakerVirtualizerEnabled(int profile, boolean value) {
        if (isMonoSpeaker()) throw new UnsupportedOperationException();
        setDapParameter(profile, DsParams.DolbyVirtualSpeakerVirtualizerControl.toInt(), new int[] { value ? 1 : 0 });
    }

    public boolean getSpeakerVirtualizerEnabled() {
        return getDapParameter(DsParams.DolbyVirtualSpeakerVirtualizerControl.toInt())[0] != 0;
    }

    public boolean getSpeakerVirtualizerEnabled(int profile) {
        return getDapParameter(profile, DsParams.DolbyVirtualSpeakerVirtualizerControl.toInt())[0] != 0;
    }

    public void setVolumeLevelerEnabled(int profile, boolean value) {
        setDapParameter(profile, DsParams.DolbyVolumeLevelerEnable.toInt(), new int[] { value ? 1 : 0 });
    }

    public boolean getVolumeLevelerEnabled(int profile) {
        return getDapParameter(profile, DsParams.DolbyVolumeLevelerEnable.toInt())[0] != 0;
    }

    public int[] getGeqBandGains(int profile) {
        return getDapParameter(profile, DsParams.GraphicEqualizerBandGains.toInt());
    }

    public void setGeqBandGains(int profile, int[] gains) {
        if (gains == null || gains.length != 20) {
            throw new IllegalArgumentException("setGeqBandGains, invalid number of elements for Equalizer band gains");
        }
        setDapParameter(profile, DsParams.GraphicEqualizerBandGains.toInt(), gains);
    }

    // ------------------------------------------------------------ misc / state

    public synchronized void resetProfileSpecificSettings(int profile) {
        checkProfile(profile);
        setIntParam(KEY_RESET_PROFILE, profile);
    }

    public boolean isProfileSpecificSettingsModified(int profile) {
        checkProfile(profile);
        byte[] buf = new byte[12];
        checkReturnValue(getParameter((profile << 16) + 0x0b000005, buf));
        return getInt(buf, 0) > 0;
    }

    /** Sends a raw 3-int parameter; the return code is deliberately ignored. */
    public int setRotationParam(int param, int value) {
        byte[] buf = new byte[12];
        putInt(buf, 0, param);
        putInt(buf, 4, 1);
        putInt(buf, 8, value);
        setParameter(CMD_SET, buf);
        return 0;
    }

    @Override
    public boolean hasControl() {
        try {
            return super.hasControl();   // throws IllegalStateException when not initialised
        } catch (IllegalStateException e) {
            Log.w(TAG, "no access to DolbyAudioEffects");
            return false;
        }
    }

    public boolean isInitialized() {
        try {
            super.hasControl();
            return true;
        } catch (IllegalStateException e) {
            Log.w(TAG, "no access to DolbyAudioEffects");
            return false;
        }
    }
}
