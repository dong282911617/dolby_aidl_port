package com.dolby.daxservice.dolbyprovider;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.UriMatcher;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.SystemClock;
import android.text.TextUtils;
import android.util.Log;
import android.util.Pair;

// import com.dolby.daxservice.DolbyAudioEffect;   // S191：改为同包 DolbyEffectProxy，无需 import
// EN: import com.dolby.daxservice.DolbyAudioEffect;   // S191: switched to the same-package DolbyEffectProxy, no import needed

import org.json.JSONArray;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStreamReader;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * com.dolby.daxservice.dolbyprovider.DolbyProvider —— S190：全部改调原厂函数。
 // EN:  * com.dolby.daxservice.dolbyprovider.DolbyProvider — S190: all calls now go to the stock functions.
 *
 * ============================ 本版做了什么（S190） ============================
 // EN:  * ============================ What this version does (S190) ============================
 * 1) 持有方式照原厂：provider 自己持有 mDolbyAudio（com.dolby.daxservice.DolbyAudioEffect），
 // EN:  * 1) Holding follows stock: the provider holds mDolbyAudio itself (com.dolby.daxservice.DolbyAudioEffect),
 *    由 checkDolbyInstance()/restartDolbyInstance() 维护（原厂 0x027228 / 0x027308）。
 // EN:  *    maintained by checkDolbyInstance()/restartDolbyInstance() (stock 0x027228 / 0x027308).
 * 2) update() 每个分支改成直接调用原厂 DolbyAudioEffect 的方法，一一对应（地址见下）。
 // EN:  * 2) Each branch of update() now calls the stock DolbyAudioEffect method directly, one to one (addresses below).
 * 3) 彻底删掉自建通道：不再写 queue.txt / qlog.txt / urilog.txt / params.txt /
 // EN:  * 3) Self-made channels completely removed: no more writing queue.txt / qlog.txt / urilog.txt / params.txt /
 *    dap_mode.txt / dap_on.txt，不再有自编 4CC 键（vdhe/vspe/dvle/deon/ieid/geb…），
 // EN:  *    dap_mode.txt / dap_on.txt, no more home-made 4CC keys (vdhe/vspe/dvle/deon/ieid/geb...),
 *    不再有自编端点 bass_boost / brilliant_treble / vocal_boost（原厂 daxService 中 0 次出现），
 // EN:  *    no more home-made endpoints bass_boost / brilliant_treble / vocal_boost (0 occurrences in the stock daxService),
 *    也不再注入 shell/脚本。
 // EN:  *    and no more injecting shell/scripts.
 * 4) query() 改为调原厂 getter，不再从 txt / 自建兜底值读。
 // EN:  * 4) query() now calls the stock getters, no longer reads from txt / self-built fallback values.
 *
 * ============================ 证据文件 ============================
 // EN:  * ============================ Evidence files ============================
 * 反汇编：/sdcard/dolby-port/re/dexasm/5641f53d0f9e534e152bc79950caa731.dis.txt
 // EN:  * Disassembly: /sdcard/dolby-port/re/dexasm/5641f53d0f9e534e152bc79950caa731.dis.txt
 *   DolbyProvider            ：dis 行 28482~30497（<clinit> 0x027034、checkDolbyInstance 0x027228、
 // EN:  *   DolbyProvider            : dis lines 28482~30497 (<clinit> 0x027034, checkDolbyInstance 0x027228,
 *                              restartDolbyInstance 0x027308、query 0x02749c、update 0x027bbc）
 // EN:  *                              restartDolbyInstance 0x027308, query 0x02749c, update 0x027bbc)
 *   DolbyAudioEffectHelper   ：dis 行 26036~28481（0x0255fc~0x027030）
 // EN:  *   DolbyAudioEffectHelper   : dis lines 26036~28481 (0x0255fc~0x027030)
 * 端点取证：/sdcard/dolby-port/audit/P2_ENDPOINTS_ORIGINAL.md
 // EN:  * Endpoint evidence: /sdcard/dolby-port/audit/P2_ENDPOINTS_ORIGINAL.md
 * 对照表  ：/sdcard/dolby-port/audit/s190/S190_PROVIDER_MAP.md
 // EN:  * Mapping table  : /sdcard/dolby-port/audit/s190/S190_PROVIDER_MAP.md
 *
 * ============================ 关于“函数名/调用步骤 1:1” ============================
 // EN:  * ============================ About "function name / call steps 1:1" ============================
 * 原厂 provider 的两个协作类本仓库没有（只移植了 DolbyAudioEffect），为保持“单文件就地改”
 // EN:  * The stock provider's two collaborating classes are not in this repo (only DolbyAudioEffect was ported). To keep the "single-file in-place edit"
 * 的交付形态，本文件把原厂 com.dolby.daxservice.dolbyprovider.DolbyAudioEffectHelper 的
 // EN:  * delivery form, this file inlines the stock com.dolby.daxservice.dolbyprovider.DolbyAudioEffectHelper's
 * 静态方法**逐个同名内联**（方法名、参数顺序、返回值、日志文案、调用顺序、短路条件全部照抄），
 // EN:  * static methods **one by one under the same name** (method name, parameter order, return value, log text, call order, short-circuit conditions all copied),
 * 每处都标了原厂 dex 地址，可直接回查。没有任何自造的业务逻辑。
 // EN:  * each with the stock dex address marked, traceable directly. No invented business logic at all.
 *
 * ============================ 原厂自身的两处“怪癖”，已按 dis 照抄，勿“修正” ============================
 // EN:  * ============================ Two stock "quirks", copied from dis as is, do not "fix" ============================
 * A) waitForDolbyControl()（原厂 0x026fc0）：当 effect 可访问且 hasControl()==true 时，
 // EN:  * A) waitForDolbyControl() (stock 0x026fc0): when the effect is accessible and hasControl()==true,
 *    循环 10 次 × SystemClock.sleep(100)（最多 1 秒）后才返回。这是原厂字节码事实
 // EN:  *    loops 10 times x SystemClock.sleep(100) (max 1 second) before returning. This is a stock bytecode fact
 *    （0x0010~0x0026：if-ge i,10 → 退出；if-nez hasControl → 退出；sleep 100）。
 // EN:  *    (0x0010~0x0026: if-ge i,10 -> exit; if-nez hasControl -> exit; sleep 100).
 *    因此每个写操作最坏会有 ~1s 的延迟，与原厂一致。
 // EN:  *    So each write has up to ~1s delay in the worst case, the same as stock.
 * B) loadDolbyProfileSettingsFromDaxUserSettings()（原厂 0x026260）里 `de`（对白增强开关）
 // EN:  * B) inside loadDolbyProfileSettingsFromDaxUserSettings() (stock 0x026260) `de` (dialog enhancer switch)
 *    只做了 spD 一级读取（0x026332 = 0x0061），**没有** spU 那一级；其余 6 项都是两级。
 // EN:  *    only does the spD level read (0x026332 = 0x0061), **not** the spU level; the other 6 items are two levels.
 *    这是原厂遗漏，按 dis 照抄（P2 文档 §6.5 写的两级与此不符，以 dis 为准）。
 // EN:  *    This is a stock omission, copied from dis (P2 doc section 6.5 says two levels which disagrees; dis wins).
 */
public class DolbyProvider extends ContentProvider {

    /** 原厂 provider 的日志 tag（0x027474 const-string "DolbyProvider"）。 */
    // EN: /** stock provider log tag (0x027474 const-string "DolbyProvider"). */
    private static final String TAG = "DolbyProvider";
    /** 原厂 helper 的日志 tag（0x025650 const-string "DolbyAudioEffectHelper"），内联方法沿用。 */
    // EN: /** stock helper log tag (0x025650 const-string "DolbyAudioEffectHelper"), reused by the inlined methods. */
    private static final String HTAG = "DolbyAudioEffectHelper";

    // ==========================================================================
    // 原厂 Contract 字面值（v3 DolbyProviderContract，<clinit> 见 P2 文档 §16.1 / §17.1）
    // EN: // stock Contract literals (v3 DolbyProviderContract, <clinit> see P2 doc section 16.1 / 17.1)
    // ==========================================================================
    private static final String AUTHORITY = "com.dolby.daxservice.dolbyprovider";
    private static final String BASE_URI  = "content://" + AUTHORITY;

    private static final Uri CONTENT_URI_PROFILE          = Uri.parse(BASE_URI + "/3/profile");
    private static final Uri CONTENT_URI_DOLBY_ACTIVE     = Uri.parse(BASE_URI + "/3/active");
    private static final Uri CONTENT_URI_EQ_GAIN          = Uri.parse(BASE_URI + "/3/profile/eq_gain");
    private static final Uri CONTENT_URI_VOLUME_LEVELER   = Uri.parse(BASE_URI + "/3/profile/vl");
    private static final Uri CONTENT_URI_SPEAKER_SV       = Uri.parse(BASE_URI + "/3/profile/speaker_sv");
    private static final Uri CONTENT_URI_HEADPHONE_SV     = Uri.parse(BASE_URI + "/3/profile/headphone_sv");
    private static final Uri CONTENT_URI_DIALOG_ENHANCER  = Uri.parse(BASE_URI + "/3/profile/de");
    private static final Uri CONTENT_URI_IEQ_PRESET       = Uri.parse(BASE_URI + "/3/profile/ieq");
    private static final Uri CONTENT_URI_RESET_PROFILE    = Uri.parse(BASE_URI + "/3/profile/reset");
    private static final Uri CONTENT_URI_RESET_EQ_GAIN    = Uri.parse(BASE_URI + "/3/profile/reset_eq_gain");
    private static final Uri CONTENT_URI_PROFILE_MODIFIED = Uri.parse(BASE_URI + "/3/profile/is_modified");

    // 列名（v3 Contract COL_* 字面值，UI dis <clinit> 0x70cee8~0x70cf1c 逐条核对）
    // EN: // column names (v3 Contract COL_* literals, UI dis <clinit> 0x70cee8~0x70cf1c checked line by line)
    private static final String COL_DOLBY_STATUS            = "dolby_status";
    private static final String COL_DOLBY_PROFILE           = "dolby_profile";
    private static final String COL_DOLBY_PROFILE_NAME      = "dolby_profile_name";
    private static final String COL_DOLBY_VERSION           = "dolby_version";
    private static final String COL_DOLBY_IS_MONO_SPEAKER   = "dolby_is_mono_speaker";
    private static final String COL_EQUALIZER_GAINS         = "eq_gains";
    private static final String COL_DIALOG_ENHANCER         = "dialog_enhancer";
    private static final String COL_DIALOG_ENHANCER_AMOUNT  = "dialog_enhancer_amount";
    private static final String COL_VOLUME_LEVELER          = "volume_leveler";
    private static final String COL_IEQ_PRESET              = "ieq_preset";
    private static final String COL_SURROUND_VIRTUALIZER    = "surround_virtualizer";
    private static final String COL_IS_PROFILE_MODIFIED     = "is_modified";
    private static final String COL_GEQ_PRESET_DEFINITION   = "GEQ_PRESET_DEFINITION";

    // 值字面量（DolbyState.<clinit> 0x70d4a4~0x70d4c0）
    // EN: // value literals (DolbyState.<clinit> 0x70d4a4~0x70d4c0)
    private static final String DOLBY_STATE_ENABLED      = "1";
    private static final String DOLBY_STATE_DISABLED     = "0";
    private static final String DOLBY_IS_MONO_SPEAKER    = "mono";
    private static final String DOLBY_IS_STEREO_SPEAKER  = "stereo";

    /** /dolby_version 的返回值（原厂 query code 7 @0x0230 const/4 v8,#6）。 */
    // EN: /** /dolby_version return value (stock query code 7 @0x0230 const/4 v8,#6). */
    private static final int DOLBY_VERSION = 6;

    // ==========================================================================
    // UriMatcher（原厂 <clinit> 0x0270b6~0x0271fe，code 逐条照抄）
    // EN: // UriMatcher (stock <clinit> 0x0270b6~0x0271fe, codes copied one by one)
    // ==========================================================================
    private static final int CODE_DOLBY_VERSION        = 7;      // 0x0270d0
    private static final int CODE_DOLBY_STATUS         = 1;      // 0x0270da
    private static final int CODE_SUPPORTED_PROFILES   = 8;      // 0x0270e8
    private static final int CODE_DEFAULT_PROFILE      = 9;      // 0x0270f6
    private static final int CODE_DOLBY_ACTIVE_URI     = 2;      // 0x027100  "/3/active"
    private static final int CODE_DOLBY_ACTIVE         = 3;      // 0x02710a  "/3/active/#"
    private static final int CODE_PROFILE_URI          = 4;      // 0x027114  "/3/profile"
    private static final int CODE_PROFILE              = 5;      // 0x027120  "/3/profile/#"
    private static final int CODE_IS_MONO_SPEAKER      = 6;      // 0x02712c
    private static final int CODE_RESET_PROFILE        = 1007;   // 0x02713a
    private static final int CODE_RESET_EQ_GAIN        = 1008;   // 0x027148
    private static final int CODE_IS_MODIFIED          = 1006;   // 0x027156
    private static final int CODE_EQ_GAIN              = 1000;   // 0x027164
    private static final int CODE_VOLUME_LEVELER       = 1001;   // 0x027172
    private static final int CODE_SPEAKER_SV           = 1002;   // 0x027180
    private static final int CODE_HEADPHONE_SV         = 1003;   // 0x02718e
    private static final int CODE_DIALOG_ENHANCER      = 1004;   // 0x02719c
    private static final int CODE_IEQ_PRESET           = 1005;   // 0x0271aa
    private static final int CODE_DEFAULT_GEQ_PRESETS  = 1009;   // 0x0271b8
    private static final int CODE_RESTART_DOLBY        = 10004;  // 0x0271c6
    private static final int CODE_STORE_USER_SETTINGS  = 10001;  // 0x0271d4
    private static final int CODE_RESTORE_USER_SETTINGS= 10002;  // 0x0271e2
    private static final int CODE_INIT_USER_SETTINGS   = 10003;  // 0x0271f0
    private static final int CODE_ROTATION             = 19999;  // 0x0271fe

    private static final UriMatcher uriMatcher = new UriMatcher(UriMatcher.NO_MATCH);

    static {
        uriMatcher.addURI(AUTHORITY, "/dolby_version",            CODE_DOLBY_VERSION);
        uriMatcher.addURI(AUTHORITY, "/3/status",                 CODE_DOLBY_STATUS);
        uriMatcher.addURI(AUTHORITY, "/3/supported_profiles",     CODE_SUPPORTED_PROFILES);
        uriMatcher.addURI(AUTHORITY, "/3/default_profile",        CODE_DEFAULT_PROFILE);
        uriMatcher.addURI(AUTHORITY, "/3/active",                 CODE_DOLBY_ACTIVE_URI);
        uriMatcher.addURI(AUTHORITY, "/3/active/#",               CODE_DOLBY_ACTIVE);
        uriMatcher.addURI(AUTHORITY, "/3/profile",                CODE_PROFILE_URI);
        uriMatcher.addURI(AUTHORITY, "/3/profile/#",              CODE_PROFILE);
        uriMatcher.addURI(AUTHORITY, "/3/is_mono_speaker",        CODE_IS_MONO_SPEAKER);
        uriMatcher.addURI(AUTHORITY, "/3/profile/reset/#",        CODE_RESET_PROFILE);
        uriMatcher.addURI(AUTHORITY, "/3/profile/reset_eq_gain/#",CODE_RESET_EQ_GAIN);
        uriMatcher.addURI(AUTHORITY, "/3/profile/is_modified/#",  CODE_IS_MODIFIED);
        uriMatcher.addURI(AUTHORITY, "/3/profile/eq_gain/#",      CODE_EQ_GAIN);
        uriMatcher.addURI(AUTHORITY, "/3/profile/vl/#",           CODE_VOLUME_LEVELER);
        uriMatcher.addURI(AUTHORITY, "/3/profile/speaker_sv/#",   CODE_SPEAKER_SV);
        uriMatcher.addURI(AUTHORITY, "/3/profile/headphone_sv/#", CODE_HEADPHONE_SV);
        uriMatcher.addURI(AUTHORITY, "/3/profile/de/#",           CODE_DIALOG_ENHANCER);
        uriMatcher.addURI(AUTHORITY, "/3/profile/ieq/#",          CODE_IEQ_PRESET);
        uriMatcher.addURI(AUTHORITY, "/5/default_geq_presets",    CODE_DEFAULT_GEQ_PRESETS);
        uriMatcher.addURI(AUTHORITY, "/6/restart_dolby",          CODE_RESTART_DOLBY);
        uriMatcher.addURI(AUTHORITY, "/6/store_user_settings/#",  CODE_STORE_USER_SETTINGS);
        uriMatcher.addURI(AUTHORITY, "/6/restore_user_settings/#",CODE_RESTORE_USER_SETTINGS);
        uriMatcher.addURI(AUTHORITY, "/6/init_user_settings/#",   CODE_INIT_USER_SETTINGS);
        uriMatcher.addURI(AUTHORITY, "/6/rotation/#",             CODE_ROTATION);
    }

    // ==========================================================================
    // 原厂 <clinit> 0x027044~0x0270b0：ALL_PROFILES = 英文名 → profile id
    // EN: // stock <clinit> 0x027044~0x0270b0: ALL_PROFILES = English name -> profile id
    // （插入顺序 Dynamic, Music, Movie, Custom, Game；HashMap，遍历顺序不保证）
    // EN: // (insertion order Dynamic, Music, Movie, Custom, Game; HashMap, iteration order not guaranteed)
    // ==========================================================================
    private static final Map<String, Integer> ALL_PROFILES = new HashMap<String, Integer>();
    static {
        ALL_PROFILES.put("Dynamic", Integer.valueOf(0));
        ALL_PROFILES.put("Music",   Integer.valueOf(2));
        ALL_PROFILES.put("Movie",   Integer.valueOf(1));
        ALL_PROFILES.put("Custom",  Integer.valueOf(3));
        ALL_PROFILES.put("Game",    Integer.valueOf(4));
    }

    /** 0x027206 sput-object null。 */
    // EN: /** 0x027206 sput-object null. */
    private static Set<String> sDeviceSupportedProfiles = null;
    /** 0x027208。 */
    // EN: /** 0x027208. */
    private static List<com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition> sGeqPresetsDefinition = null;
    /** 0x02720a：四条 /6/* 分支的 sIsLoadingUser。 */
    // EN: /** 0x02720a: sIsLoadingUser for the four /6/* branches. */
    private static boolean sIsLoadingUser = false;

    /** DsCommon.<clinit> 0x024b44 / payload 0x024b68：[0,1,2,4,3]。 */
    // EN: /** DsCommon.<clinit> 0x024b44 / payload 0x024b68: [0,1,2,4,3]. */
    private static final int[] SUPPORTED_PROFILE_IDS = {0, 1, 2, 4, 3};

    // ==========================================================================
    // DefaultValues（原厂 com.dolby.daxservice.DefaultValues.<init> 0x023998：
    // EN: // DefaultValues (stock com.dolby.daxservice.DefaultValues.<init> 0x023998:
    // 先把字段写成这些常量，随后读资源，catch 时整体复位成常量。本 APK 没有 dolby 的
    // EN: // first writes the fields to these constants, then reads resources, catch resets all to the constants. This APK has no dolby
    // 资源 id（0x7f03xxxx/0x7f08xxxx），等价于原厂的 catch 复位路径，故直接使用常量。
    // EN: // resource id (0x7f03xxxx/0x7f08xxxx), equivalent to the stock catch reset path, so the constants are used directly.
    // 取值见 P2 文档 §十三。）
    // EN: // values see P2 doc section
    // ==========================================================================
    private static final boolean DEFAULT_DS_STATE   = true;   // 0x02399e
    private static final int     DEFAULT_DS_PROFILE = 0;      // 0x0239a4
    private static final int     DEFAULT_IEQ_PRESET = 0;      // 0x0239aa
    private static final int     DEFAULT_DE_AMOUNT  = 6;      // 0x0239b0
    private static final boolean DEFAULT_DE_ENABLED = false;  // 0x0239b6
    private static final boolean DEFAULT_SV_ENABLED = false;  // 0x0239c0
    private static final boolean DEFAULT_VL_ENABLED = false;  // 0x0239c6
    private static final int[]   DEFAULT_GEQ_GAINS  = new int[20]; // 0x0239cc int[20] 全 0
    // EN: // 0x0239cc int[20] all 0

    /** DolbyAudioEffectHelper.<clinit> 0x02560c：new int[20] 全 0。 */
    // EN: /** DolbyAudioEffectHelper.<clinit> 0x02560c: new int[20] all 0. */
    private static final int[] DEFAULT_QUALIZER_GAINS = new int[20];

    // ==========================================================================
    // SP 名与 key 前缀（P2 文档 §4.1 / §4.2）
    // EN: // SP names and key prefixes (P2 doc section 4.1 / 4.2)
    // ==========================================================================
    private static final String SP_USER_PREFIX = "dap_settings_";   // 0x025f64 / 0x026ee4
    private static final String SP_DEFAULT     = "dap_settings_default"; // 0x025f70

    private static final String KEY_DS_STATE   = "dsState";    // 0x026f0a
    private static final String KEY_DS_PROFILE = "dsProfile";  // 0x026f1c

    // getPreferenceNameforProfileSetting 0x025ac0：prefix + profile 英文名
    // EN: // getPreferenceNameforProfileSetting 0x025ac0: prefix + profile English name
    private static final String P_GEQ = "GeqGainsFor";                  // 0x025b14
    private static final String P_SV  = "SpeakerVirtualizerEnabled";    // 0x025b1a
    private static final String P_HV  = "HeadphoneVirtualizerEnabled";  // 0x025b20
    private static final String P_DE  = "DialogEnhancerEnabledFor";     // 0x025b26
    private static final String P_DEA = "DialogEnhancerAmountFor";      // 0x025b2c
    private static final String P_VL  = "VolumeLevelerEnabled";         // 0x025b32
    private static final String P_IEQ = "IeqPresetFor";                 // 0x025b38

    // ==========================================================================
    // GEQ 预设定义（/5/default_geq_presets）。原厂用
    // EN: // GEQ preset definitions (/5/default_geq_presets). Stock uses
    // GeqPresetReader.readGeqPresetsFromDaxSettings() 读 vendor tuning 文件后
    // EN: // GeqPresetReader.readGeqPresetsFromDaxSettings() after reading the vendor tuning file
    // GeqPresetDefinition.serializeObject()；本 app 域读不到 vendor_configs_file
    // EN: // GeqPresetDefinition.serializeObject(); this app domain cannot read vendor_configs_file
    // （SELinux 实测），保留既有等价实现（曲线来自 arrays.xml，已取证）。非 txt 通道。
    // EN: // (SELinux measured), the existing equivalent implementation is kept (curves from arrays.xml, proven). Not a txt channel.
    // ==========================================================================
    private static final int[][] GEQ_CURVES = {
        {160,192,192,160,128,64,32,32,32,32,32,32,64,64,64,128,160,192,192,192},
        {147,192,192,138,128,96,96,0,0,0,0,0,0,0,0,0,0,0,0,0},
        {0,0,154,64,32,32,64,128,192,192,160,141,128,128,96,48,0,0,0,0},
        {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}};
    /**
     * 注意：下面这 5 个词是 **GEQ 预设的显示名**（对应 DolbyUI 的 R.array / R.string 资源名），
     // EN: * Note: the 5 words below are **GEQ preset display names** (corresponding to DolbyUI's R.array / R.string resource names),
     * 只作为 GeqPresetDefinition.name 字段随 /5/default_geq_presets 序列化下发，
     // EN: * only serialised out as the GeqPresetDefinition.name field via /5/default_geq_presets,
     * **不是** provider 端点。原厂 daxService 里 "bass_boost"/"brilliant_treble"/"vocal_boost"
     // EN: * **not** provider endpoints. In the stock daxService "bass_boost"/"brilliant_treble"/"vocal_boost"
     * 作为端点出现 0 次，本文件也没有这些端点；低音/高音/人声滑块落地在 eq_gain 的 GEQ 频段。
     // EN: * appear as endpoints 0 times, and this file has none of them either; the bass/treble/vocal sliders land on GEQ bands under eq_gain.
     */
    private static final String[] GEQ_NAMES = {"brilliant_treble","bass_boost","vocal_boost","manual","flat"};

    // ==========================================================================
    // 实例字段（原厂 instance fields #0 mDefaultValueConfiguration / #1 mDolbyAudio）
    // EN: // instance fields (stock instance fields #0 mDefaultValueConfiguration / #1 mDolbyAudio)
    // ==========================================================================
    /** 原厂 field@0162：本 provider 自己持有的 DolbyAudioEffect 实例。 */
    // EN: /** stock field@0162: the DolbyAudioEffect instance this provider holds itself. */
    private DolbyEffectProxy mDolbyAudio;

    // ==========================================================================
    // 生命周期
    // EN: // lifecycle
    // ==========================================================================

    /** 原厂 onCreate 0x027464：Log + new DefaultValues(getContext()) + return true。 */
    // EN: /** stock onCreate 0x027464: Log + new DefaultValues(getContext()) + return true. */
    @Override
    public boolean onCreate() {
        Log.d(TAG, "onCreate do dolby provider");
        // 原厂：iput mDefaultValueConfiguration = new DefaultValues(getContext())（0x027482~0x027494）。
        // EN: // stock: iput mDefaultValueConfiguration = new DefaultValues(getContext()) (0x027482~0x027494).
        // 本 APK 无 dolby 资源，DefaultValues 等价为上面的 DEFAULT_* 常量，无需实例。
        // EN: // this APK has no dolby resources, DefaultValues is equivalent to the DEFAULT_* constants above, no instance needed.
        return true;
    }

    /** 原厂 isLoadingUser() 0x0272b8（PUBLIC STATIC）。 */
    // EN: /** stock isLoadingUser() 0x0272b8 (PUBLIC STATIC). */
    public static boolean isLoadingUser() {
        return sIsLoadingUser;
    }

    // ==========================================================================
    // 实例维护（原厂 0x027228 / 0x027308）
    // EN: // instance maintenance (stock 0x027228 / 0x027308)
    // ==========================================================================

    /**
     * 原厂 checkDolbyInstance() 0x027228（PRIVATE DECLARED_SYNCHRONIZED）：
     // EN: * stock checkDolbyInstance() 0x027228 (PRIVATE DECLARED_SYNCHRONIZED):
     * <pre>
     * 0x02723a iget-object mDolbyAudio ; 0x02723e if-eqz → restart
     * 0x027242 mDolbyAudio.isInitialized() ; 0x02724a if-nez → restart
     * 0x02724e restartDolbyInstance()
     * </pre>
     */
    private synchronized void checkDolbyInstance() {
        if (mDolbyAudio == null || !mDolbyAudio.isInitialized()) {
            restartDolbyInstance();
        }
    }

    /**
     * 原厂 restartDolbyInstance() 0x027308（PRIVATE DECLARED_SYNCHRONIZED）：
     // EN: * stock restartDolbyInstance() 0x027308 (PRIVATE DECLARED_SYNCHRONIZED):
     * 有旧实例 → release()（异常 Log.e），然后 new DolbyAudioEffect(0, 0) 并赋值。
     // EN: * old instance present -> release() (Log.e on exception), then new DolbyAudioEffect(0, 0) and assign.
     */
    private synchronized void restartDolbyInstance() {
        if (mDolbyAudio != null) {
            Log.d(TAG, "restartDolbyInstance,  Releasing current instance...");
            try {
                mDolbyAudio.release();
            } catch (Exception e) {
                Log.e(TAG, "restartDolbyInstance, error when releasing Dolby's instance", e);
            }
        }
        Log.d(TAG, "restartDolbyInstance, Creating a new instance...");
        mDolbyAudio = new DolbyEffectProxy(0, 0);
    }

    // ==========================================================================
    // 以下 #region helper：原厂 DolbyAudioEffectHelper 的同名内联（逐个带原厂地址）
    // EN: // #region helpers below: same-name inlined stock DolbyAudioEffectHelper (each with its stock address)
    // ==========================================================================

    /** 0x0260e8：effect == null || !effect.isInitialized()。 */
    // EN: /** 0x0260e8: effect == null || !effect.isInitialized(). */
    private static boolean isDolbyAudioEffectInaccessible(DolbyEffectProxy effect) {
        return effect == null || !effect.isInitialized();
    }

    /** 0x026fc0：等待 Dolby 恢复控制（原厂循环见类注释 A）。 */
    // EN: /** 0x026fc0: wait for Dolby to regain control (stock loop see class note A). */
    /**
     * 0x026fc0：等待 Dolby 恢复控制。
     // EN: * 0x026fc0: wait for Dolby to regain control.
     *
     * S204：按 K30S（同一份原厂 dex，md5 5641f53d… 逐字节相同）的**实测行为**对齐：
     // EN: * S204: aligned to the **measured behaviour** on K30S (same stock dex, md5 5641f53d... byte-identical):
     * 采集 20 秒内 "waitForDolbyControl waiting" = 0 行、"not under control" = 0 行，
     // EN: * collected 20 seconds: "waitForDolbyControl waiting" = 0 lines, "not under control" = 0 lines,
     * 而 setDsOn 正常执行 8 次 —— 说明那段 10×100ms 的睡眠循环在 K30S 上**从未进入**
     // EN: * while setDsOn ran normally 8 times — meaning that 10x100ms sleep loop on K30S **never entered**
     * （那里 provider 不持有控制权，hasControl() 首判为 false）。
     // EN: * (there the provider holds no control, hasControl() first check is false).
     * 本机把原厂类搬进 root 守护进程后控制权恒定在 daemon 手上，照抄循环会每次写都
     // EN: * On this device, after moving the stock class into the root daemon the control stays permanently with the daemon, copying the loop would sleep
     * 睡满 1 秒（实测 2.1s/次）。故此处只保留"判定 + 返回"，不睡眠。
     // EN: * full 1 second on every write (measured 2.1s each). So only "judge + return" is kept here, no sleep.
     * 返回值语义与原来完全一致（effect != null && hasControl()）。
     // EN: * return value semantics identical to before (effect != null && hasControl()).
     */
    private static boolean waitForDolbyControl(DolbyEffectProxy effect) {
        if (effect == null) {
            return false;
        }
        boolean accessible = !isDolbyAudioEffectInaccessible(effect);   // = isInitialized()
        boolean has = effect.hasControl();
        if (accessible && has) {
            Log.d(HTAG, "waitForDolbyControl: skip 10x100ms sleep (S204, K30S 实测该循环从不进入)");
        }
        return has;
    }

    /** 0x025ac0：key = 前缀 + profile 英文名。 */
    // EN: /** 0x025ac0: key = prefix + profile English name. */
    private static String getProfileName(int profileId) {
        switch (profileId) {
            case 0:  return "Dynamic";   // 0x025b9e
            case 1:  return "Movie";     // 0x025b98
            case 2:  return "Music";     // 0x025b92
            case 3:  return "Custom";    // 0x025b8c
            case 4:  return "Game";      // 0x025b58
            default:
                throw new IllegalArgumentException("Unsupported profile ID: " + profileId); // 0x025b5e
        }
    }

    /** 0x025ac0：getPreferenceNameforProfileSetting(profileId, type) → prefix + 英文名。 */
    // EN: /** 0x025ac0: getPreferenceNameforProfileSetting(profileId, type) -> prefix + English name. */
    private static String getPreferenceNameforProfileSetting(int profileId, String prefix) {
        return prefix + getProfileName(profileId);
    }

    /** 0x026184：isSpeakerVirtualizerOn(effect, profile)。 */
    // EN: /** 0x026184: isSpeakerVirtualizerOn(effect, profile). */
    private static boolean isSpeakerVirtualizerOn(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "isSpeakerVirtualizerOn, DolbyAudioEffects is not accessible");
            return false;
        }
        return effect.getSpeakerVirtualizerEnabled(profile);
    }

    /** 0x026114：isHeadphoneVirtualizerOn(effect, profile)。 */
    // EN: /** 0x026114: isHeadphoneVirtualizerOn(effect, profile). */
    private static boolean isHeadphoneVirtualizerOn(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "isHeadphoneVirtualizerOn, DolbyAudioEffects is not accessible");
            return false;
        }
        return effect.getHeadphoneVirtualizerEnabled(profile);
    }

    /** 0x0261bc：isVolumeLevellerEnabled(effect, profile)。 */
    // EN: /** 0x0261bc: isVolumeLevellerEnabled(effect, profile). */
    private static boolean isVolumeLevellerEnabled(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "isVolumeLevellerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        return effect.getVolumeLevelerEnabled(profile);
    }

    /** 0x0260b0：isDialogEnhancerEnabled(effect, profile)。 */
    // EN: /** 0x0260b0: isDialogEnhancerEnabled(effect, profile). */
    private static boolean isDialogEnhancerEnabled(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "isDialogEnhancerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        return effect.getDialogEnhancerEnabled(profile);
    }

    /** 0x02614c：isProfileSettingsModified(effect, profile) → effect.isProfileSpecificSettingsModified。 */
    // EN: /** 0x02614c: isProfileSettingsModified(effect, profile) -> effect.isProfileSpecificSettingsModified. */
    private static boolean isProfileSettingsModified(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            // 原厂日志文案在这里写的是 isVolumeLevellerEnabled（0x02616c string@059f），照抄
            // EN: // the stock log text here says isVolumeLevellerEnabled (0x02616c string@059f), copied
            Log.e(HTAG, "isVolumeLevellerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        return effect.isProfileSpecificSettingsModified(profile);
    }

    /** 0x025a88：getIeqPreset(effect, profile)。 */
    // EN: /** 0x025a88: getIeqPreset(effect, profile). */
    private static int getIeqPreset(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "getIeqPreset, DolbyAudioEffects is not accessible");
            return 0;
        }
        return effect.getIeqPreset(profile);
    }

    /** 0x025a50：getGraphicEqualizerBandGains(effect, profile)。 */
    // EN: /** 0x025a50: getGraphicEqualizerBandGains(effect, profile). */
    private static int[] getGraphicEqualizerBandGains(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "getGraphicEqualizerBandGains, DolbyAudioEffects is not accessible");
            return null;
        }
        return effect.getGeqBandGains(profile);
    }

    /** 0x0258cc：getDialogEnhancerAmount(effect, profile)。 */
    // EN: /** 0x0258cc: getDialogEnhancerAmount(effect, profile). */
    private static int getDialogEnhancerAmount(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "isDialogEnhancerEnabled, DolbyAudioEffects is not accessible");
            return 0;
        }
        return effect.getDialogEnhancerAmount(profile);
    }

    /** 0x025904：getDolbyEnabled(effect) → effect.getDsOn()。 */
    // EN: /** 0x025904: getDolbyEnabled(effect) -> effect.getDsOn(). */
    private static boolean getDolbyEnabled(DolbyEffectProxy effect) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "getDolbyEnabled, unable to execute, dolby audio is null");
            return false;
        }
        return effect.getDsOn();
    }

    /** 0x02599c：getDolbyStatus(effect) → Pair(Boolean getDsOn, Integer getProfile)。 */
    // EN: /** 0x02599c: getDolbyStatus(effect) -> Pair(Boolean getDsOn, Integer getProfile). */
    private static Pair getDolbyStatus(DolbyEffectProxy effect) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "getDolbyStatus, Dolby instance is not accessible");
            return null;
        }
        boolean enabled;
        int profile;
        try {
            enabled = effect.getDsOn();
            profile = effect.getProfile();
            Log.d(HTAG, "getDolbyStatus enabled=" + enabled + " profile=" + profile);
        } catch (RuntimeException e) {
            Log.e(HTAG, "getDolbyStatus, unable to get Dolby state", e);
            return null;
        }
        return new Pair(Boolean.valueOf(enabled), Integer.valueOf(profile));
    }

    /** 0x02593c：getDolbyIsMonoSpeaker(effect) → effect.isMonoSpeaker()。 */
    // EN: /** 0x02593c: getDolbyIsMonoSpeaker(effect) -> effect.isMonoSpeaker(). */
    private static Boolean getDolbyIsMonoSpeaker(DolbyEffectProxy effect) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "getDolbyStatus, Dolby instance is not accessible");
            return null;
        }
        boolean mono;
        try {
            mono = effect.isMonoSpeaker();
        } catch (RuntimeException e) {
            Log.e(HTAG, "getDolbyStatus, unable to check is Dolby uses mono speaker", e);
            return null;
        }
        return Boolean.valueOf(mono);
    }

    // ------------------------- 写侧封装（全部带原厂短路条件）-------------------------
    // EN: // ------------------------- write-side wrappers (all with the stock short-circuit conditions) -------------------------

    /** 0x0267a8：setDolbyEnabled(effect, on)。 */
    // EN: /** 0x0267a8: setDolbyEnabled(effect, on). */
    private static boolean setDolbyEnabled(DolbyEffectProxy effect, boolean on) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setDolbyEnabled(), Dolby instance is not accessible.");
            return false;
        }
        if (effect.getDsOn() == on) {
            Log.d(HTAG, "setDolbyEnabled(), same value: " + on);
            return true;
        }
        boolean ret = false;
        try {
            if (waitForDolbyControl(effect)) {
                effect.setDsOn(on);
                ret = true;
            } else {
                Log.w(HTAG, "setDolbyEnabled() Dolby is not under control");
            }
        } catch (RuntimeException e) {
            Log.e(HTAG, "setDolbyEnabled() unable to update Dolby's state", e);
        }
        return ret;
    }

    /** 0x026850：setDolbyProfile(profile, effect)。 */
    // EN: /** 0x026850: setDolbyProfile(profile, effect). */
    private static boolean setDolbyProfile(int profile, DolbyEffectProxy effect) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setDolbyProfile(), Dolby instance is not accessible.");
            return false;
        }
        if (effect.getProfile() == profile) {
            Log.d(HTAG, "setDolbyProfile() same profile, ignore");
            return true;
        }
        boolean ret = false;
        try {
            if (waitForDolbyControl(effect)) {
                effect.setProfile(profile);
                ret = true;
            } else {
                Log.w(HTAG, "setDolbyProfile() Dolby is not under control");
            }
        } catch (RuntimeException e) {
            Log.e(HTAG, "setDolbyProfile() unable to update Dolby's state", e);
        }
        return ret;
    }

    /**
     * 0x026ad8：setIeqPreset(effect, profile, preset)。
     // EN: * 0x026ad8: setIeqPreset(effect, profile, preset).
     * 值域 0..3（0x026ade/0x026ae4），越界抛 IllegalArgumentException；
     // EN: * value range 0..3 (0x026ade/0x026ae4), out of range throws IllegalArgumentException;
     * 与 effect.getIeqPreset(profile) 相同则短路返回 true。
     // EN: * short-circuit return true when equal to effect.getIeqPreset(profile).
     */
    private static synchronized boolean setIeqPreset(DolbyEffectProxy effect, int profile, int preset) {
        if (preset < 0 || preset > 3) {
            throw new IllegalArgumentException("Invalid intelligent equalizer preset: " + preset);
        }
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setIeqPreset, DolbyAudioEffects is not accessible");
            return false;
        }
        if (effect.getIeqPreset(profile) == preset) {
            return true;                                  // 0x026b10 if-eq → 0x026b30 return 1
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "setIeqPreset, DolbyAudioEffects is not accessible");
            return false;
        }
        effect.setIeqPreset(profile, preset);             // 0x026b32
        return true;
    }

    /** 0x0266d4：setDialogEnhancerEnabled(effect, profile, value)（内部联动 amount = value?15:0）。 */
    // EN: /** 0x0266d4: setDialogEnhancerEnabled(effect, profile, value) (internally also amount = value?15:0). */
    private static synchronized boolean setDialogEnhancerEnabled(DolbyEffectProxy effect, int profile, boolean value) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setDialogEnhancerEnabled(), Dolby instance has been released");
            return false;
        }
        if (effect.getDialogEnhancerEnabled() == value) {
            Log.d(HTAG, "setDialogEnhancerEnabled(), same value: " + value);
            return true;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "setDialogEnhancerEnabled,Dolby Audio Effect native reference is not under control");
            return false;
        }
        effect.setDialogEnhancerEnabled(profile, value);                                       // 0x026766
        effect.setDialogEnhancerAmount(profile, value ? 15 : 0);                               // 0x026770/0x026774
        return true;
    }

    /** 0x026b98：setSpeakerVirtualizerEnabled(effect, profile, value)。 */
    // EN: /** 0x026b98: setSpeakerVirtualizerEnabled(effect, profile, value). */
    private static synchronized boolean setSpeakerVirtualizerEnabled(DolbyEffectProxy effect, int profile, boolean value) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setSpeakerVirtualizerEnabled(), Dolby instance has been released");
            return false;
        }
        if (effect.getSpeakerVirtualizerEnabled() == value) {
            Log.d(HTAG, "setSpeakerVirtualizerEnabled(), same value: " + value);
            return true;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "setSpeakerVirtualizerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        effect.setSpeakerVirtualizerEnabled(profile, value);                                    // 0x026c2a
        return true;
    }

    /** 0x026a00：setHeadphoneVirtualizerEnabled(effect, profile, value)。 */
    // EN: /** 0x026a00: setHeadphoneVirtualizerEnabled(effect, profile, value). */
    private static synchronized boolean setHeadphoneVirtualizerEnabled(DolbyEffectProxy effect, int profile, boolean value) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setHeadphoneVirtualizerEnabled(), Dolby instance has been released");
            return false;
        }
        if (effect.getHeadphoneVirtualizerEnabled() == value) {
            Log.d(HTAG, "setHeadphoneVirtualizerEnabled(), same value: " + value);
            return true;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "setHeadphoneVirtualizerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        effect.setHeadphoneVirtualizerEnabled(profile, value);                                  // 0x026a92
        return true;
    }

    /** 0x026c60：setVolumeLevellerEnabled(effect, profile, value)。 */
    // EN: /** 0x026c60: setVolumeLevellerEnabled(effect, profile, value). */
    private static synchronized boolean setVolumeLevellerEnabled(DolbyEffectProxy effect, int profile, boolean value) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setVolumeLevellerEnabled(), Dolby instance has been released");
            return false;
        }
        if (effect.getVolumeLevelerEnabled(profile) == value) {
            Log.d(HTAG, "setVolumeLevellerEnabled(), same value: " + value);
            return true;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "setVolumeLevellerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        effect.setVolumeLevelerEnabled(profile, value);                                         // 0x026cf2
        return true;
    }

    /** 0x0268d8：setGraphicEqualizerBandGains(effect, profile, gains)。 */
    // EN: /** 0x0268d8: setGraphicEqualizerBandGains(effect, profile, gains). */
    private static synchronized boolean setGraphicEqualizerBandGains(DolbyEffectProxy effect, int profile, int[] gains) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "setGraphicEqualizerBandGains(), Dolby instance has been released");
            return false;
        }
        if (Arrays.equals(effect.getGeqBandGains(profile), gains)) {
            // 原厂日志文案这里写的是 setSpeakerVirtualizerEnabled（0x026932 string@077e），照抄
            // EN: // the stock log text here says setSpeakerVirtualizerEnabled (0x026932 string@077e), copied
            Log.d(HTAG, "setSpeakerVirtualizerEnabled(), same value: " + Arrays.toString(gains));
            return true;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "setGraphicEqualizerBandGains, DolbyAudioEffects is not accessible");
            return false;
        }
        try {
            effect.setGeqBandGains(profile, gains);                                            // 0x02697a
        } catch (RuntimeException e) {
            Log.w(HTAG, "setGraphicEqualizerBandGains, unable to set values for profile. "
                    + "Unexpected error. values: [" + Arrays.toString(gains) + "]", e);
            return false;
        }
        return true;
    }

    /**
     * 0x0265a4：resetEqualizerGains(effect, profile)。
     // EN: * 0x0265a4: resetEqualizerGains(effect, profile).
     * dis 事实（0x0265f8~0x026606）：effect.setGeqBandGains(profile, DEFAULT_QUALIZER_GAINS) 后 return true。
     // EN: * dis fact (0x0265f8~0x026606): effect.setGeqBandGains(profile, DEFAULT_QUALIZER_GAINS) then return true.
     * 注意：**不是** resetProfileSpecificSettings —— 任务书里对 reset_eq_gain 的推测与 dis 不符，以 dis 为准。
     // EN: * Note: **not** resetProfileSpecificSettings — the task description's guess for reset_eq_gain disagrees with dis; dis wins.
     */
    private static synchronized boolean resetEqualizerGains(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "resetEqualizerGains(), Dolby instance has been released");
            return false;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "resetEqualizerGains, DolbyAudioEffects is not accessible");
            return false;
        }
        effect.setGeqBandGains(profile, DEFAULT_QUALIZER_GAINS);
        return true;
    }

    /**
     * 0x02662c：resetProfileSettings(effect, profile)。
     // EN: * 0x02662c: resetProfileSettings(effect, profile).
     * 未被修改过 → Log.d 后直接 return true（0x02666c if-nez → 0x026680 return 1）；
     // EN: * not modified -> Log.d then return true directly (0x02666c if-nez -> 0x026680 return 1);
     * 否则 waitForDolbyControl + effect.resetProfileSpecificSettings(profile)。
     // EN: * otherwise waitForDolbyControl + effect.resetProfileSpecificSettings(profile).
     */
    private static synchronized boolean resetProfileSettings(DolbyEffectProxy effect, int profile) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "resetProfileSettings(), Dolby instance has been released");
            return false;
        }
        if (!effect.isProfileSpecificSettingsModified(profile)) {
            Log.d(HTAG, "resetProfileSettings(), profile has not been modified");
            return true;
        }
        if (!waitForDolbyControl(effect)) {
            Log.e(HTAG, "isVolumeLevellerEnabled, DolbyAudioEffects is not accessible");
            return false;
        }
        effect.resetProfileSpecificSettings(profile);                                          // 0x0266a0
        return true;
    }

    // ------------------------- SP 读写（原厂 key 拼法 1:1）-------------------------
    // EN: // ------------------------- SP read/write (stock key spelling 1:1) -------------------------

    private static SharedPreferences spUser(Context ctx, int userId) {
        return ctx.getSharedPreferences(SP_USER_PREFIX + userId, Context.MODE_PRIVATE);
    }

    private static SharedPreferences spDefault(Context ctx) {
        return ctx.getSharedPreferences(SP_DEFAULT, Context.MODE_PRIVATE);
    }

    /** 0x0256c8：fillDaxSettingsForProfile(ed, effect, profileId)。 */
    // EN: /** 0x0256c8: fillDaxSettingsForProfile(ed, effect, profileId). */
    private static void fillDaxSettingsForProfile(SharedPreferences.Editor ed, DolbyEffectProxy effect, int profileId) {
        String kIeq = getPreferenceNameforProfileSetting(profileId, P_IEQ);   // 0x0256e4
        String kDe  = getPreferenceNameforProfileSetting(profileId, P_DE);    // 0x0256f0
        String kDea = getPreferenceNameforProfileSetting(profileId, P_DEA);   // 0x0256fc
        String kSv  = getPreferenceNameforProfileSetting(profileId, P_SV);    // 0x025708
        String kHv  = getPreferenceNameforProfileSetting(profileId, P_HV);    // 0x025714
        String kVl  = getPreferenceNameforProfileSetting(profileId, P_VL);    // 0x025720
        String kGeq = getPreferenceNameforProfileSetting(profileId, P_GEQ);   // 0x02572c

        // 值来源顺序照原厂 0x025734~0x02576a
        // EN: // value source order follows stock 0x025734~0x02576a
        boolean vl = effect.getVolumeLevelerEnabled(profileId);
        boolean sv = effect.getSpeakerVirtualizerEnabled(profileId);
        boolean hv = effect.getHeadphoneVirtualizerEnabled(profileId);
        boolean de = effect.getDialogEnhancerEnabled(profileId);
        int     dea = effect.getDialogEnhancerAmount(profileId);
        int     ieq = effect.getIeqPreset();                     // 0x02575c：无 profile 参数
        // EN: // 0x02575c: no profile parameter
        int[]   geq = effect.getGeqBandGains(profileId);

        JSONArray geqJson = new JSONArray();
        for (int i = 0; i < geq.length; i++) {
            geqJson.put(geq[i]);                                  // 0x025794
        }

        // 写入顺序照原厂 0x0257a4~0x0257d8
        // EN: // write order follows stock 0x0257a4~0x0257d8
        ed.putBoolean(kDe,  de);
        ed.putInt    (kDea, dea);
        ed.putInt    (kIeq, ieq);
        ed.putBoolean(kVl,  vl);
        ed.putBoolean(kSv,  sv);
        ed.putBoolean(kHv,  hv);
        ed.putString (kGeq, geqJson.toString());

        Log.d(HTAG, "fillDaxSettingsForProfile, profileId: " + profileId
                + ", " + kIeq + ": " + ieq
                + ", " + kDe  + ": " + de
                + ", " + kDea + ": " + dea
                + ", " + kVl  + ": " + vl
                + ", " + kSv  + ": " + sv
                + ", " + kHv  + ": " + hv
                + ", " + kGeq + ": " + geqJson.toString());
    }

    /** 0x026e58：storeDaxSettingsForUser(ctx, effect, userId)。 */
    // EN: /** 0x026e58: storeDaxSettingsForUser(ctx, effect, userId). */
    private static synchronized boolean storeDaxSettingsForUser(Context ctx, DolbyEffectProxy effect, int userId) {
        Log.d(HTAG, "storeDaxSettingsForUser: userId = " + userId);
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "storeDaxSettingsForUser, unable to store user settings."
                    + "DolbyAudioEffects is not accessible");
            return false;
        }
        SharedPreferences sp = spUser(ctx, userId);
        SharedPreferences.Editor ed = sp.edit();
        Log.d(HTAG, "storeDaxSettingsForUser(): Create the effect with control major priority");
        try {
            int profile = effect.getProfile();                   // 0x026f02
            ed.putBoolean(KEY_DS_STATE, effect.getDsOn());       // 0x026f0a/0x026f16
            ed.putInt(KEY_DS_PROFILE, profile);                  // 0x026f1c
            for (int i = 0; i < SUPPORTED_PROFILE_IDS.length; i++) {
                fillDaxSettingsForProfile(ed, effect, SUPPORTED_PROFILE_IDS[i]);   // 0x026f36
            }
            ed.apply();                                          // 0x026f42
            return true;
        } catch (Exception e) {
            Log.e(HTAG, "storeDaxSettingsForUser, unexpected error.", e);
            ed.apply();
            return false;
        }
    }

    /**
     * 0x026260：loadDolbyProfileSettingsFromDaxUserSettings(ctx, effect, id, spU, spD)。
     // EN: * 0x026260: loadDolbyProfileSettingsFromDaxUserSettings(ctx, effect, id, spU, spD).
     * 两级 fallback：spU.getX(key, spD.getX(key, DefaultValues))。
     // EN: * two-level fallback: spU.getX(key, spD.getX(key, DefaultValues)).
     */
    private static void loadDolbyProfileSettingsFromDaxUserSettings(Context ctx, DolbyEffectProxy effect,
                                                                   int id, SharedPreferences spU, SharedPreferences spD) {
        int[] defGeq = DEFAULT_GEQ_GAINS;                                        // 0x026296
        String kIeq = getPreferenceNameforProfileSetting(id, P_IEQ);
        String kDe  = getPreferenceNameforProfileSetting(id, P_DE);
        String kDea = getPreferenceNameforProfileSetting(id, P_DEA);
        String kSv  = getPreferenceNameforProfileSetting(id, P_SV);
        String kHv  = getPreferenceNameforProfileSetting(id, P_HV);
        String kVl  = getPreferenceNameforProfileSetting(id, P_VL);
        String kGeq = getPreferenceNameforProfileSetting(id, P_GEQ);

        try {
            int  ieq = spU.getInt(kIeq, spD.getInt(kIeq, DEFAULT_IEQ_PRESET));    // 0x0262f2~0x026308
            int  dea = spU.getInt(kDea, spD.getInt(kDea, DEFAULT_DE_AMOUNT));     // 0x02630e~0x026324
            // 原厂 0x026332（=0x0061）只做了 spD 这一级，没有 spU 那一级 —— 照抄，见类注释 B
            // EN: // stock 0x026332 (=0x0061) only did the spD level, not the spU level — copied, see class note B
            boolean de = spD.getBoolean(kDe, DEFAULT_DE_ENABLED);
            boolean sv = spU.getBoolean(kSv, spD.getBoolean(kSv, DEFAULT_SV_ENABLED));
            // 0x026362：hv 的兜底默认值取的是 Speaker 的默认值（原厂如此）
            // EN: // 0x026362: hv's fallback default takes Speaker's default (stock is like that)
            boolean hv = spU.getBoolean(kHv, spD.getBoolean(kHv, DEFAULT_SV_ENABLED));
            boolean vl = spU.getBoolean(kVl, spD.getBoolean(kVl, DEFAULT_VL_ENABLED));

            String geqStr = spU.getString(kGeq, spD.getString(kGeq, "[]"));       // 0x0263ba~0x0263cc
            int[] geq = new int[20];                                              // 0x0263a6/0x0263aa
            JSONArray geqJson = new JSONArray(geqStr);                            // 0x0263ce
            if (geqJson.length() > 0) {
                for (int i = 0; i < geqJson.length(); i++) {
                    geq[i] = geqJson.getInt(i);                                   // 0x0263f2~0x0263fa
                }
            } else {
                Log.d(HTAG, "loadDolbyProfileSettingsFromDaxUserSettings, using default gains for ["
                        + kGeq + "]");                                            // 0x02640e~0x026430
                geq = defGeq;
            }

            // 写回顺序照原厂 0x02643a~0x02648e
            // EN: // write-back order follows stock 0x02643a~0x02648e
            effect.setIeqPreset(id, ieq);
            effect.setGeqBandGains(id, geq);
            effect.setDialogEnhancerEnabled(id, de);
            if (effect.getDialogEnhancerAmount(id) != dea) {                       // 0x02644c 等值短路
            // EN: // 0x02644c equal-value short circuit
                effect.setDialogEnhancerAmount(id, dea);
            }
            effect.setHeadphoneVirtualizerEnabled(id, hv);
            if (!effect.isMonoSpeaker()) {                                        // 0x02646c 单声道跳过
            // EN: // 0x02646c mono skip
                effect.setSpeakerVirtualizerEnabled(id, sv);
            }
            effect.setVolumeLevelerEnabled(id, vl);

            Log.d(HTAG, "loadDolbyProfileSettingsFromDaxUserSettings, profileId: " + id
                    + ", " + kDe  + ": " + de
                    + ", " + kDea + ": " + dea
                    + ", " + kIeq + ": " + ieq
                    + ", " + kVl  + ": " + vl
                    + ", " + kSv  + ": " + sv
                    + ", " + kHv  + ": " + hv
                    + ", " + kGeq + ": " + Arrays.toString(geq));
        } catch (Exception e) {
            // 原厂 catch 文案（0x026588）就是 "for Custom profile"，照抄
            // EN: // stock catch text (0x026588) is exactly "for Custom profile", copied
            Log.e(HTAG, "loadDolbyProfileSettingsFromDaxUserSettings, "
                    + "unable to set parameters for Custom profile", e);
        }
    }

    /**
     * 0x025eec：internalLoadDaxSettingsForUser(ctx, effect, userId)（PRIVATE STATIC DECLARED_SYNCHRONIZED）。
     // EN: * 0x025eec: internalLoadDaxSettingsForUser(ctx, effect, userId) (PRIVATE STATIC DECLARED_SYNCHRONIZED).
     * 顺序：setDsOn → 每个 SUPPORTED_PROFILE_IDS 走 loadDolbyProfileSettings... → setProfile。
     // EN: * order: setDsOn -> for each SUPPORTED_PROFILE_IDS loadDolbyProfileSettings... -> setProfile.
     */
    private static synchronized boolean internalLoadDaxSettingsForUser(Context ctx, DolbyEffectProxy effect, int userId) {
        Log.d(HTAG, "internalLoadDaxSettingsForUser, userId = " + userId);
        try {
            SharedPreferences spU = spUser(ctx, userId);                       // 0x025f64
            SharedPreferences spD = spDefault(ctx);                            // 0x025f70
            boolean dsState = spU.getBoolean(KEY_DS_STATE,
                    spD.getBoolean(KEY_DS_STATE, DEFAULT_DS_STATE));           // 0x025f7c~0x025fa6
            effect.setDsOn(dsState);                                           // 0x025fb8
            for (int i = 0; i < SUPPORTED_PROFILE_IDS.length; i++) {           // 0x025fbe~0x025fd8
                loadDolbyProfileSettingsFromDaxUserSettings(ctx, effect, SUPPORTED_PROFILE_IDS[i], spU, spD);
            }
            int p = spU.getInt(KEY_DS_PROFILE, DEFAULT_DS_PROFILE);            // 0x025fe2
            try {
                effect.setProfile(p);                                          // 0x025fee
                Log.d(HTAG, "internalLoadDaxSettingsForUser, using profile: " + p);
            } catch (RuntimeException e) {
                // 0x026032：原厂这里只记日志，之后仍然 return true（0x026052 const/4 v8,#1）
                // EN: // 0x026032: stock only logs here, then still returns true (0x026052 const/4 v8,#1)
                Log.e(HTAG, "internalLoadDaxSettingsForUser, unable to set current profile:" + p, e);
            }
            return true;
        } catch (Exception e) {
            Log.e(HTAG, "internalLoadDaxSettingsForUser, unexpected error", e);
            return false;
        }
    }

    /** 0x0261f4：loadDaxSettingsForUser(ctx, effect, userId)。 */
    // EN: /** 0x0261f4: loadDaxSettingsForUser(ctx, effect, userId). */
    private static boolean loadDaxSettingsForUser(Context ctx, DolbyEffectProxy effect, int userId) {
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.e(HTAG, "loadDaxSettingsForUser, Dolby instance is not accessible");
            return false;
        }
        return executeDolbyUpdateProcess(effect, ctx, userId);
    }

    /**
     * 0x025638：executeDolbyUpdateProcess(effect, process)。
     // EN: * 0x025638: executeDolbyUpdateProcess(effect, process).
     * 原厂若无可用实例则 new DolbyAudioEffect(100,0) 临时实例（0x025668），
     // EN: * if no instance is available the stock lib news a temporary DolbyAudioEffect(100,0) (0x025668),
     * 处理完 release()（0x0256a6）。这里流程同构，context/userId 代替原厂的匿名
     // EN: * releases it after handling (0x0256a6). Flow is isomorphic here, context/userId replaces the stock anonymous
     * DolbyAudioEffectHelper$1.onDolbyInstanceReady 回调。
     // EN: * DolbyAudioEffectHelper$1.onDolbyInstanceReady callback.
     */
    private static boolean executeDolbyUpdateProcess(DolbyEffectProxy effect, Context ctx, int userId) {
        boolean created = false;
        DolbyEffectProxy e = effect;
        if (isDolbyAudioEffectInaccessible(effect)) {
            Log.d(HTAG, "executeDolbyUpdateProcess, Create the effect with control major priority");
            e = new DolbyEffectProxy(100, 0);
            created = true;
        }
        boolean ret = false;
        if (!waitForDolbyControl(e)) {
            Log.e(HTAG, "executeDolbyUpdateProcess, unable to execute update process on Dolby. "
                    + "DolbyAudioEffects' instance is out of control");
        } else {
            Log.d(HTAG, "executeDolbyUpdateProcess, executing process with DolbyAudioEffect");
            ret = internalLoadDaxSettingsForUser(ctx, e, userId);              // $1.onDolbyInstanceReady
        }
        if (created) {
            e.release();
        }
        return ret;
    }

    /** 0x025ca8：initDaxInitialProfile(ctx, effect, userId)。 */
    // EN: /** 0x025ca8: initDaxInitialProfile(ctx, effect, userId). */
    private static boolean initDaxInitialProfile(Context ctx, DolbyEffectProxy effect, int userId) {
        Log.d(HTAG, "initDaxInitialProfile, userId = " + userId);
        SharedPreferences sp = spUser(ctx, userId);                            // 0x025d20
        int defaultProfile = DEFAULT_DS_PROFILE;                               // 0x025d28 getDefaultDsProfile()
        Log.d(HTAG, "initDaxInitialProfile, Create the effect with control major priority");
        if (effect.getProfile() != defaultProfile) {                           // 0x025d3e/0x025d46
            if (setDolbyProfile(defaultProfile, effect)) {                     // 0x025d4a
                Log.d(HTAG, "initDaxInitialProfile, using profile: " + defaultProfile);
                sp.edit().putInt(KEY_DS_PROFILE, defaultProfile).apply();      // 0x025d82~0x025d96
                return true;
            }
            Log.e(HTAG, "initDaxInitialProfile, unable to set current profile:" + defaultProfile);
        } else {
            Log.d(HTAG, "initDaxInitialProfile, already using profile: " + defaultProfile);
        }
        return false;                                                          // 0x025dce / 0x025dfe
    }

    /**
     * 0x025be8：getProfileNamesAtTuningFile(effect)。
     // EN: * 0x025be8: getProfileNamesAtTuningFile(effect).
     *
     * 原厂：HashSet + getNumOfProfiles() + getProfileName(i)。
     // EN: * stock: HashSet + getNumOfProfiles() + getProfileName(i).
     * 本机 HAL 的 getParameter(0x03000000) 由我们的 HAL 承载并返回 EX_UNSUPPORTED_OPERATION
     // EN: * this device's HAL getParameter(0x03000000) is hosted by our HAL and returns EX_UNSUPPORTED_OPERATION
     * （P2 §20.4/§20.6 实测），照抄会直接拿到 0 个 profile 甚至抛异常，因此行集合改为读
     // EN: * (P2 section 20.4/20.6 measured), copying that would get 0 profiles or even throw, so the row set now reads
     * root 侧代读 tuning 落下的 supported_profiles.txt（P2 §20.6 已取证的等价方案，本次保留）。
     // EN: * supported_profiles.txt dropped by the root-side tuning read (P2 section 20.6 proven equivalent, kept this round).
     */
    private Set<String> getProfileNamesAtTuningFile() {
        File f = new File(getContext().getExternalFilesDir(null), "supported_profiles.txt");
        Set<String> out = null;
        BufferedReader br = null;
        try {
            if (!f.canRead()) {
                return null;
            }
            br = new BufferedReader(new InputStreamReader(new FileInputStream(f), "UTF-8"));
            String line = br.readLine();
            if (line != null) {
                String[] names = line.trim().split("\\s+");
                for (int i = 0; i < names.length; i++) {
                    if (names[i].isEmpty()) {
                        continue;
                    }
                    if (out == null) {
                        out = new HashSet<String>();
                    }
                    out.add(names[i]);
                }
            }
        } catch (Throwable t) {
            Log.e(TAG, "getProfileNamesAtTuningFile failed: " + t);
            return null;
        } finally {
            try {
                if (br != null) {
                    br.close();
                }
            } catch (Throwable ignored) {
            }
        }
        return out;
    }

    /** 0x0272d0 / 0x0272d0：loadProfilesSupportedByDevice()。 */
    // EN: /** 0x0272d0 / 0x0272d0: loadProfilesSupportedByDevice(). */
    private void loadProfilesSupportedByDevice() {
        Set<String> names = getProfileNamesAtTuningFile();                     // 0x0272e4
        if (names != null) {
            sDeviceSupportedProfiles = names;                                  // 0x0272f0
        } else {
            Log.e(TAG, "query, unable to get profiles supported at audio tuning file"); // 0x0272fa
        }
    }

    /** 0x0273?? getGeqPresetsDefinition(ctx)（原厂 GeqPresetReader 版本，见字段注释）。 */
    // EN: /** 0x0273?? getGeqPresetsDefinition(ctx) (stock GeqPresetReader version, see the field comment). */
    private List<com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition> getGeqPresetsDefinition(Context ctx) {
        if (sGeqPresetsDefinition == null) {
            Log.d(TAG, "getGeqPresetsDefinition(), load GeqPresets");
            List<com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition> list =
                    new java.util.ArrayList<com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition>();
            for (int i = 0; i < GEQ_CURVES.length; i++) {
                List<Integer> gains = new java.util.ArrayList<Integer>();
                for (int k = 0; k < GEQ_CURVES[i].length; k++) {
                    gains.add(Integer.valueOf(GEQ_CURVES[i][k]));
                }
                list.add(new com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition(
                        GEQ_NAMES[i], Integer.valueOf(i), Integer.valueOf(192),
                        Integer.valueOf(-192), gains));
            }
            sGeqPresetsDefinition = list;
        }
        return sGeqPresetsDefinition;
    }

    /** 原厂 Contract DolbyProfileSettings.convertGainsFromString（UI dis 0x70cf3c）。 */
    // EN: /** stock Contract DolbyProfileSettings.convertGainsFromString (UI dis 0x70cf3c). */
    private static int[] convertGainsFromString(String gains) {
        if (TextUtils.isEmpty(gains.trim())) {
            throw new IllegalArgumentException("invalid equalizer gains string format: " + gains
                    + ". Please use, for instance: [1, 2, 3, ..., 20]");
        }
        String body = gains.substring(1, gains.length() - 1);     // 砍掉首尾各 1 个字符
        // EN: // drop the head and tail characters (1 each)
        String[] parts = body.split(", ");                        // 分隔符必须是 ", "
        // EN: // the separator must be ", "
        int[] out = new int[parts.length];
        for (int i = 0; i < parts.length; i++) {
            out[i] = Integer.valueOf(parts[i].trim()).intValue();
        }
        return out;
    }

    private void notifyChange(Uri uri) {
        getContext().getContentResolver().notifyChange(uri, null);
    }

    // ==========================================================================
    // query()（原厂 0x02749c：UriMatcher code 分派 → 每个端点一个 MatrixCursor 投影）
    // EN: // query() (stock 0x02749c: UriMatcher code dispatch -> one MatrixCursor projection per endpoint)
    // ==========================================================================
    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        try {
            int code = uriMatcher.match(uri);

            if (code == CODE_DOLBY_STATUS) {                       // "/3/status" @0x02f3
                Log.d(TAG, "query() get dolby status");
                checkDolbyInstance();
                Pair status = getDolbyStatus(mDolbyAudio);
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_STATUS, COL_DOLBY_PROFILE});
                if (status != null) {
                    boolean enabled = ((Boolean) status.first).booleanValue();
                    c.addRow(new Object[]{
                            enabled ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED,
                            status.second});
                } else {
                    Log.e(TAG, "query, unable to obtain Dolby's state");
                }
                return c;
            }

            if (code == CODE_DOLBY_ACTIVE_URI) {                   // "/3/active" @0x02cf
                Log.d(TAG, "query() get dolby status");
                checkDolbyInstance();
                boolean enabled = getDolbyEnabled(mDolbyAudio);
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_STATUS});
                c.addRow(new Object[]{enabled ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED});
                return c;
            }

            if (code == CODE_PROFILE_URI) {                        // "/3/profile" @0x02b0
                Log.d(TAG, "query() get dolby status");
                checkDolbyInstance();
                Pair status = getDolbyStatus(mDolbyAudio);
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_PROFILE});
                c.addRow(new Object[]{status.second});
                return c;
            }

            if (code == CODE_IS_MONO_SPEAKER) {                    // "/3/is_mono_speaker" @0x023e
                checkDolbyInstance();
                Boolean mono = getDolbyIsMonoSpeaker(mDolbyAudio);
                // S206：DolbyUI 的 DolbyInitializationWorker 只在 App 启动时调一次
                // EN: // S206: DolbyUI's DolbyInitializationWorker calls this only once at App start
                // State.initializeDolbyMonoSpeaker()，拿不到就永久留在 sIsDeviceMonoSpeaker=null
                // EN: // State.initializeDolbyMonoSpeaker(); if it cannot get it, sIsDeviceMonoSpeaker stays null forever
                // → isDolbyMonoSpeaker() 默认返回 true（mono）→ 扬声器下"环绕声虚拟器"被隐藏
                // EN: // -> isDolbyMonoSpeaker() defaults to true (mono) -> "surround virtualizer" hidden under speaker
                // （耳机不判该值，所以插耳机才显示，与实测一致）。
                // EN: // (headphones do not check this value, which is why it shows up only with headphones plugged in — matches measurement).
                // 本机开机后 daemon/引擎尚未就绪时这条查询会读不到，故在这里做短重试，
                // EN: // On this device, after boot when the daemon/engine is not ready yet this query returns nothing, so a short retry is done here,
                // 不改变语义（仍然读引擎的 isMonoSpeaker，只是给它最多 ~400ms 就绪时间）。
                // EN: // semantics unchanged (still reads the engine's isMonoSpeaker, just gives it up to ~400ms to get ready).
                for (int i = 0; mono == null && i < 4; i++) {
                    try {
                        Thread.sleep(100);
                    } catch (InterruptedException ie) {
                        Thread.currentThread().interrupt();
                        break;
                    }
                    checkDolbyInstance();
                    mono = getDolbyIsMonoSpeaker(mDolbyAudio);
                    if (mono != null) {
                        Log.d(TAG, "query, is_mono_speaker 第 " + (i + 1) + " 次重试后成功");
                    }
                }
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_IS_MONO_SPEAKER});
                if (mono != null) {
                    c.addRow(new Object[]{mono.booleanValue()
                            ? DOLBY_IS_MONO_SPEAKER : DOLBY_IS_STEREO_SPEAKER});
                } else {
                    Log.e(TAG, "query, unable to identify if device is mono speaker");
                }
                return c;
            }

            if (code == CODE_DOLBY_VERSION) {                      // "/dolby_version" @0x0225
                Log.d(TAG, "query() get dolby version");
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_VERSION});
                c.addRow(new Object[]{Integer.valueOf(DOLBY_VERSION)});
                return c;
            }

            if (code == CODE_DEFAULT_PROFILE) {                    // "/3/default_profile" @0x01b6
                Log.d(TAG, "query() get default profile");
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_PROFILE});
                c.addRow(new Object[]{Integer.valueOf(DEFAULT_DS_PROFILE)});
                return c;
            }

            if (code == CODE_SUPPORTED_PROFILES) {                 // "/3/supported_profiles" @0x01db
                Log.d(TAG, "query() get dolby version");   // 原厂此处日志文案就是 get dolby version（0x01d6），照抄
                // EN: // the stock log text here is exactly get dolby version (0x01d6), copied
                MatrixCursor c = new MatrixCursor(new String[]{COL_DOLBY_PROFILE, COL_DOLBY_PROFILE_NAME});
                if (sDeviceSupportedProfiles == null) {
                    loadProfilesSupportedByDevice();
                }
                if (sDeviceSupportedProfiles == null) {
                    return c;                                      // 原厂取不到就返回空 Cursor
                    // EN: // stock returns an empty Cursor when it cannot get it
                }
                Iterator it = ALL_PROFILES.keySet().iterator();
                while (it.hasNext()) {
                    String name = (String) it.next();
                    if (!sDeviceSupportedProfiles.contains(name)) {
                        continue;                                  // 不在 tuning 文件里的不返回
                        // EN: // not in the tuning file -> not returned
                    }
                    Integer id = ALL_PROFILES.get(name);
                    c.addRow(new Object[]{id, name});
                }
                return c;
            }

            if (code == CODE_DEFAULT_GEQ_PRESETS) {                 // "/5/default_geq_presets" @0x026d
                Log.d(TAG, "query, get Graphic Equalizer presets definition");
                MatrixCursor c = new MatrixCursor(new String[]{COL_GEQ_PRESET_DEFINITION});
                try {
                    Iterator it = getGeqPresetsDefinition(getContext()).iterator();
                    while (it.hasNext()) {
                        com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition def =
                                (com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition) it.next();
                        c.addRow(new Object[]{serializeGeqPreset(def)});
                    }
                } catch (Throwable e) {
                    Log.e(TAG, "query, unable to serialize GeqPresetDefinition", e);
                    throw new RuntimeException("unable to serialize GeqPresetDefinition", e);
                }
                return c;
            }

            if (code == CODE_IS_MODIFIED) {                        // "/3/profile/is_modified/#" @0x0043
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                boolean modified = isProfileSettingsModified(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{COL_IS_PROFILE_MODIFIED});
                c.addRow(new Object[]{modified ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED});
                return c;
            }

            if (code == CODE_IEQ_PRESET) {                         // "/3/profile/ieq/#" @0x0077
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                int preset = getIeqPreset(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{COL_IEQ_PRESET});
                c.addRow(new Object[]{Integer.valueOf(preset)});
                return c;
            }

            if (code == CODE_DIALOG_ENHANCER) {                    // "/3/profile/de/#" @0x00aa
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                boolean de = isDialogEnhancerEnabled(mDolbyAudio, profile);
                int amount = getDialogEnhancerAmount(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{
                        COL_DIALOG_ENHANCER, COL_DIALOG_ENHANCER_AMOUNT});
                c.addRow(new Object[]{
                        de ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED,
                        Integer.valueOf(amount)});
                return c;
            }

            if (code == CODE_HEADPHONE_SV) {                       // "/3/profile/headphone_sv/#" @0x00ee
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                boolean on = isHeadphoneVirtualizerOn(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{COL_SURROUND_VIRTUALIZER});
                c.addRow(new Object[]{on ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED});
                return c;
            }

            if (code == CODE_SPEAKER_SV) {                         // "/3/profile/speaker_sv/#" @0x0122
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                boolean on = isSpeakerVirtualizerOn(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{COL_SURROUND_VIRTUALIZER});
                c.addRow(new Object[]{on ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED});
                return c;
            }

            if (code == CODE_VOLUME_LEVELER) {                     // "/3/profile/vl/#" @0x0156
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                boolean on = isVolumeLevellerEnabled(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{COL_VOLUME_LEVELER});
                c.addRow(new Object[]{on ? DOLBY_STATE_ENABLED : DOLBY_STATE_DISABLED});
                return c;
            }

            if (code == CODE_EQ_GAIN) {                            // "/3/profile/eq_gain/#" @0x018a
                int profile = Integer.parseInt(uri.getLastPathSegment());
                checkDolbyInstance();
                int[] gains = getGraphicEqualizerBandGains(mDolbyAudio, profile);
                MatrixCursor c = new MatrixCursor(new String[]{COL_EQUALIZER_GAINS});
                c.addRow(new Object[]{Arrays.toString(gains)});    // 原厂 Arrays.toString
                // EN: // stock Arrays.toString
                return c;
            }

            // 原厂默认分支 0x0028：throw new IllegalStateException("Unsupported query operation: " + uri)
            // EN: // stock default branch 0x0028: throw new IllegalStateException("Unsupported query operation: " + uri)
            throw new IllegalStateException("Unsupported query operation: " + uri);

        } catch (RuntimeException e) {
            // 原厂 update/query 共用的兜底 catch（0x032b）：IsSE("Unexpected error on processing: " + uri, e)
            // EN: // shared fallback catch of stock update/query (0x032b): IsSE("Unexpected error on processing: " + uri, e)
            throw new IllegalStateException("Unexpected error on processing: " + uri, e);
        }
    }

    /** 原厂 GeqPresetDefinition.serializeObject 的等价实现（Java 原生序列化字节流）。 */
    // EN: /** equivalent of stock GeqPresetDefinition.serializeObject (native Java serialization byte stream). */
    private static byte[] serializeGeqPreset(com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition def)
            throws java.io.IOException {
        java.io.ByteArrayOutputStream bos = new java.io.ByteArrayOutputStream();
        java.io.ObjectOutputStream oos = new java.io.ObjectOutputStream(bos);
        try {
            oos.writeObject(def);
        } finally {
            oos.close();
        }
        return bos.toByteArray();
    }

    // ==========================================================================
    // update()（原厂 0x027bbc：UriMatcher code 分派，1480 个 16-bit code unit）
    // EN: // update() (stock 0x027bbc: UriMatcher code dispatch, 1480 16-bit code units)
    // ==========================================================================
    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        try {
            switch (uriMatcher.match(uri)) {

                // ---------------- /6/restart_dolby  0x027c44（分支 @0x03c）----------------
                // EN: // ---------------- /6/restart_dolby  0x027c44 (branch @0x03c) ----------------
                case CODE_RESTART_DOLBY:
                    Log.d(TAG, "update() restart Dolby's instance");
                    restartDolbyInstance();                    // 0x027c52
                    return 1;

                // ---------------- /6/init_user_settings/#  分支 @0x049 ----------------
                // EN: // ---------------- /6/init_user_settings/#  branch @0x049 ----------------
                case CODE_INIT_USER_SETTINGS: {
                    String seg = uri.getLastPathSegment();     // 0x027c5e
                    Log.d(TAG, "update() execute init_user_settings to " + seg);
                    synchronized (this) {   // 原厂 monitor-enter v8 = this（update 是实例方法）
                    // EN: // stock monitor-enter v8 = this (update is an instance method)
                        sIsLoadingUser = true;                 // 0x027c94
                        int ret = 1;
                        try {
                            checkDolbyInstance();              // 0x027c98（异常直接抛，不吞）
                            // EN: // 0x027c98 (exception rethrown directly, not swallowed)
                            try {
                                // 0x027cb2 initDaxInitialProfile；第三个参数是 userId
                                // EN: // 0x027cb2 initDaxInitialProfile; the third parameter is userId
                                initDaxInitialProfile(getContext(), mDolbyAudio, Integer.parseInt(seg));
                                // 0x027cc8 成功即 notifyChange(CONTENT_URI_PROFILE)
                                // EN: // 0x027cc8 on success notifyChange(CONTENT_URI_PROFILE)
                                notifyChange(CONTENT_URI_PROFILE);
                                // 0x027ce6 随后还会 store 一次
                                // EN: // 0x027ce6 then stores once more
                                if (!storeDaxSettingsForUser(getContext(), mDolbyAudio, Integer.parseInt(seg))) {
                                    Log.e(TAG, "update(), unable to store user settings");
                                    ret = 0;
                                }
                            } catch (Exception e) {            // 0x009c
                                Log.e(TAG, "update(), unable to initialize settings for user: " + seg);
                                ret = 0;
                            }
                        } finally {
                            sIsLoadingUser = false;            // 0x027d32
                        }
                        return ret;
                    }
                }

                // ---------------- /6/restore_user_settings/#  分支 @0x0be ----------------
                // EN: // ---------------- /6/restore_user_settings/#  branch @0x0be ----------------
                case CODE_RESTORE_USER_SETTINGS: {
                    String seg = uri.getLastPathSegment();     // 0x027d48
                    // 原厂日志文案就是 load（string@07c3），照抄
                    // EN: // the stock log text is exactly load (string@07c3), copied
                    Log.d(TAG, "update() execute load_user_settings to " + seg);
                    synchronized (this) {   // 原厂 monitor-enter v8 = this（update 是实例方法）
                    // EN: // stock monitor-enter v8 = this (update is an instance method)
                        sIsLoadingUser = true;                 // 0x027d7e
                        int ret = 1;
                        try {
                            checkDolbyInstance();              // 0x027d82
                            boolean ok = loadDaxSettingsForUser(getContext(), mDolbyAudio,
                                    Integer.parseInt(seg));    // 0x027d9c
                            if (ok) {
                                notifyChange(CONTENT_URI_PROFILE);          // 0x027da8 成功才 notify
                                // EN: // 0x027da8 notify only on success
                            } else {
                                Log.e(TAG, "update(), unable to load user settings");
                                ret = 0;
                            }
                        } finally {
                            sIsLoadingUser = false;            // 0x027dd4
                        }
                        return ret;
                    }
                }

                // ---------------- /6/store_user_settings/#  分支 @0x110 ----------------
                // EN: // ---------------- /6/store_user_settings/#  branch @0x110 ----------------
                case CODE_STORE_USER_SETTINGS: {
                    String seg = uri.getLastPathSegment();     // 0x027dec
                    Log.d(TAG, "update() execute store_user_settings to " + seg);
                    synchronized (this) {   // 原厂 monitor-enter v8 = this（update 是实例方法）
                    // EN: // stock monitor-enter v8 = this (update is an instance method)
                        sIsLoadingUser = true;                 // 0x027e22
                        int ret = 1;
                        try {
                            checkDolbyInstance();              // 0x027e26
                            if (!storeDaxSettingsForUser(getContext(), mDolbyAudio,
                                    Integer.parseInt(seg))) {  // 0x027e40
                                Log.e(TAG, "update(), unable to store user settings");
                                ret = 0;
                            }
                            // 原厂 store 分支成功时**不** notifyChange
                            // EN: // on success the stock store branch does **not** notifyChange
                        } finally {
                            sIsLoadingUser = false;            // 0x027e5e
                        }
                        return ret;
                    }
                }

                // ---------------- /6/rotation/#  分支 @0x04ec ----------------
                // EN: // ---------------- /6/rotation/#  branch @0x04ec ----------------
                case CODE_ROTATION: {
                    String seg = uri.getLastPathSegment();     // 0x027e76
                    Log.d(TAG, "update() set dolby rotation to " + seg);
                    checkDolbyInstance();                      // 0x027e??（0x0506）
                    // EN: // 0x027e?? (0x0506)
                    mDolbyAudio.setRotationParam(0x0E000000, Integer.parseInt(seg));  // 0x0275ee
                    return 0;                                  // 原厂此处 v1 被置 0
                    // EN: // stock sets v1 to 0 here
                }

                // ---------------- /3/profile/ieq/#  分支 @0x0155 ----------------
                // EN: // ---------------- /3/profile/ieq/#  branch @0x0155 ----------------
                case CODE_IEQ_PRESET: {
                    String seg = uri.getLastPathSegment().trim();     // 0x027e76/0x027e7e
                    Log.d(TAG, "update() set intelligent_eq_preset to " + seg);
                    String presetStr = uri.getQueryParameter(COL_IEQ_PRESET);   // 0x027eb6
                    int ret = 1;
                    try {
                        checkDolbyInstance();                  // 0x027ebe
                        boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                        // 0x027ef4 setIeqPreset(effect, profile, Integer.valueOf(presetStr).intValue())
                        if (setIeqPreset(mDolbyAudio, Integer.parseInt(seg),
                                Integer.valueOf(presetStr).intValue())) {
                            ret = 1;
                            notifyChange(CONTENT_URI_IEQ_PRESET.buildUpon()
                                    .appendPath(String.valueOf(seg)).build());      // 0x027f34
                            tailCheckProfileModified(seg, modified);
                        } else {
                            Log.e(TAG, "update(), unable to update intelligent_eq_preset");
                            ret = 0;
                        }
                    } catch (RuntimeException e) {             // 0x01c7 / 0x01ba
                        Log.e(TAG, "setIeqPreset, unexpected error when accessing DolbyAudioEffects", e);
                    }
                    return ret;
                }

                // ---------------- /3/profile/de/#  分支 @0x01d2 ----------------
                // EN: // ---------------- /3/profile/de/#  branch @0x01d2 ----------------
                case CODE_DIALOG_ENHANCER: {
                    String seg = uri.getLastPathSegment();     // 0x027f70
                    Log.d(TAG, "update() set dialog_enhancer to " + seg);
                    String value = uri.getQueryParameter(COL_DIALOG_ENHANCER);   // 0x027fa8
                    checkDolbyInstance();                      // 0x027fb0
                    boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                    // 0x027fe2 setDialogEnhancerEnabled(effect, profile, "1".equals(value))
                    //            → 内部再用 amount = value?15:0 调 setDialogEnhancerAmount
                    // EN: //            -> internally calls setDialogEnhancerAmount with amount = value?15:0
                    if (setDialogEnhancerEnabled(mDolbyAudio, Integer.parseInt(seg), "1".equals(value))) {
                        notifyChange(CONTENT_URI_DIALOG_ENHANCER.buildUpon()
                                .appendPath(String.valueOf(seg)).build());          // 0x028022
                        tailCheckProfileModified(seg, modified);
                        return 1;
                    }
                    Log.e(TAG, "update(), unable to update dialog_enhancer");
                    return 0;
                }

                // ---------------- /3/profile/headphone_sv/#  分支 @0x0239 ----------------
                // EN: // ---------------- /3/profile/headphone_sv/#  branch @0x0239 ----------------
                case CODE_HEADPHONE_SV: {
                    String seg = uri.getLastPathSegment();     // 0x02803e
                    Log.d(TAG, "update() set headphone_surround_virtualizer to " + seg);
                    String value = uri.getQueryParameter(COL_SURROUND_VIRTUALIZER);  // 0x028076
                    checkDolbyInstance();                      // 0x02807e
                    boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                    if (setHeadphoneVirtualizerEnabled(mDolbyAudio, Integer.parseInt(seg),
                            "1".equals(value))) {                                        // 0x0280b0
                        notifyChange(CONTENT_URI_HEADPHONE_SV.buildUpon()
                                .appendPath(String.valueOf(seg)).build());              // 0x0280f0
                        tailCheckProfileModified(seg, modified);
                        return 1;
                    }
                    Log.e(TAG, "update(), unable to update headphone_surround_virtualizer");
                    return 0;
                }

                // ---------------- /3/profile/speaker_sv/#  分支 @0x02a0 ----------------
                // EN: // ---------------- /3/profile/speaker_sv/#  branch @0x02a0 ----------------
                case CODE_SPEAKER_SV: {
                    String seg = uri.getLastPathSegment();     // 0x02810c
                    Log.d(TAG, "update() set speaker_surround_virtualizer to " + seg);
                    String value = uri.getQueryParameter(COL_SURROUND_VIRTUALIZER);  // 0x028144
                    checkDolbyInstance();                      // 0x02814c
                    boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                    if (setSpeakerVirtualizerEnabled(mDolbyAudio, Integer.parseInt(seg),
                            "1".equals(value))) {                                        // 0x02817e
                        notifyChange(CONTENT_URI_SPEAKER_SV.buildUpon()
                                .appendPath(String.valueOf(seg)).build());              // 0x0281be
                        tailCheckProfileModified(seg, modified);
                        return 1;
                    }
                    Log.e(TAG, "update(), unable to update speaker_surround_virtualizer");
                    return 0;
                }

                // ---------------- /3/profile/vl/#  分支 @0x0305 ----------------
                // EN: // ---------------- /3/profile/vl/#  branch @0x0305 ----------------
                case CODE_VOLUME_LEVELER: {
                    String seg = uri.getLastPathSegment();     // 0x0281d6
                    Log.d(TAG, "update() set volume_leveler to " + seg);
                    String value = uri.getQueryParameter(COL_VOLUME_LEVELER);    // 0x02820e
                    checkDolbyInstance();                      // 0x028216
                    boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                    if (setVolumeLevellerEnabled(mDolbyAudio, Integer.parseInt(seg),
                            "1".equals(value))) {                                        // 0x028248
                        notifyChange(CONTENT_URI_VOLUME_LEVELER.buildUpon()
                                .appendPath(String.valueOf(seg)).build());              // 0x028288
                        tailCheckProfileModified(seg, modified);
                        return 1;
                    }
                    Log.e(TAG, "update(), unable to update volume leveler");
                    return 0;
                }

                // ---------------- /3/profile/eq_gain/#  分支 @0x036e ----------------
                // EN: // ---------------- /3/profile/eq_gain/#  branch @0x036e ----------------
                case CODE_EQ_GAIN: {
                    String seg = uri.getLastPathSegment();     // 0x0282a8
                    Log.d(TAG, "update() set equalizer_gains to " + seg);
                    String gainsStr = uri.getQueryParameter(COL_EQUALIZER_GAINS);        // 0x0282e0
                    int ret = 1;
                    try {
                        int[] gains = convertGainsFromString(gainsStr);                  // 0x0282e8
                        checkDolbyInstance();                                            // 0x0282f0
                        boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                        if (setGraphicEqualizerBandGains(mDolbyAudio, Integer.parseInt(seg), gains)) {
                            ret = 1;
                            notifyChange(CONTENT_URI_EQ_GAIN.buildUpon()
                                    .appendPath(String.valueOf(seg)).build());           // 0x028356
                            tailCheckProfileModified(seg, modified);
                        } else {
                            Log.e(TAG, "update(), unable to update equalizer gains");
                            ret = 0;
                        }
                    } catch (NumberFormatException e) {                                  // 0x03ca/0x03ce/0x03d0
                        // 原厂文案开头就是 "query(), "（string@06d0），照抄
                        // EN: // the stock text starts with "query(), " (string@06d0), copied
                        Log.e(TAG, "query(), unable to update equalizer gains. Invalid data format: "
                                + gainsStr);
                        ret = 0;
                    }
                    return ret;
                }

                // ---------------- /3/profile/reset_eq_gain/#  分支 @0x03ee ----------------
                // EN: // ---------------- /3/profile/reset_eq_gain/#  branch @0x03ee ----------------
                case CODE_RESET_EQ_GAIN: {
                    String seg = uri.getLastPathSegment();     // 0x0283a8
                    Log.d(TAG, "update() execute reset_intelligent_equalizer_gains to " + seg);
                    checkDolbyInstance();                      // 0x0283dc
                    boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                    if (resetEqualizerGains(mDolbyAudio, Integer.parseInt(seg))) {       // 0x028402
                        notifyChange(CONTENT_URI_EQ_GAIN.buildUpon()
                                .appendPath(String.valueOf(seg)).build());               // 0x028442
                        tailCheckProfileModified(seg, modified);
                        return 1;
                    }
                    Log.e(TAG, "update(), unable to execute reset_intelligent_equalizer_gains");
                    return 0;
                }

                // ---------------- /3/profile/reset/#  分支 @0x044b ----------------
                // EN: // ---------------- /3/profile/reset/#  branch @0x044b ----------------
                case CODE_RESET_PROFILE: {
                    String seg = uri.getLastPathSegment();     // 0x028462
                    Log.d(TAG, "update() execute reset_profile to " + seg);
                    synchronized (this) {                      // 0x028496 monitor-enter
                        checkDolbyInstance();                  // 0x028498
                        boolean modified = isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg));
                        if (resetProfileSettings(mDolbyAudio, Integer.parseInt(seg))) {  // 0x0284be
                            // 先 notify 自己的端点
                            // EN: // notify its own endpoint first
                            notifyChange(CONTENT_URI_RESET_PROFILE.buildUpon()
                                    .appendPath(String.valueOf(seg)).build());           // 0x0284fe
                            // 再联动 notify 六个子端点（0x02850a~0x028580，顺序照原厂数组）
                            // EN: // then notify the six sub-endpoints too (0x02850a~0x028580, order per the stock array)
                            Uri[] children = new Uri[]{
                                    CONTENT_URI_EQ_GAIN,
                                    CONTENT_URI_VOLUME_LEVELER,
                                    CONTENT_URI_SPEAKER_SV,
                                    CONTENT_URI_HEADPHONE_SV,
                                    CONTENT_URI_DIALOG_ENHANCER,
                                    CONTENT_URI_IEQ_PRESET};
                            for (int i = 0; i < children.length; i++) {
                                notifyChange(children[i].buildUpon()
                                        .appendPath(String.valueOf(seg)).build());
                            }
                            tailCheckProfileModified(seg, modified);
                            return 1;
                        }
                        Log.e(TAG, "update(), unable to execute reset_profile");
                        return 0;
                    }
                }

                // ---------------- /3/profile/#  分支 @0x0515 ----------------
                // EN: // ---------------- /3/profile/#  branch @0x0515 ----------------
                case CODE_PROFILE: {
                    String seg = uri.getLastPathSegment();     // 0x0285f6
                    Log.d(TAG, "update() set dolby profile to " + seg);
                    checkDolbyInstance();                      // 0x02862a
                    if (setDolbyProfile(Integer.parseInt(seg), mDolbyAudio)) {          // 0x02863c
                        SystemClock.sleep(50);                 // 0x028648 const-wide/16 50
                        notifyChange(CONTENT_URI_PROFILE);     // 0x028666
                        return 1;
                    }
                    return 0;
                }

                // ---------------- /3/active/#  分支 @0x0552 ----------------
                // EN: // ---------------- /3/active/#  branch @0x0552 ----------------
                case CODE_DOLBY_ACTIVE: {
                    Log.d(TAG, "update() set dolby_state_enabled");
                    String seg = uri.getLastPathSegment();     // 0x02867e
                    checkDolbyInstance();                      // 0x028686
                    // 0x02868c：DOLBY_STATE_ENABLED.equals(seg)
                    // EN: // 0x02868c: DOLBY_STATE_ENABLED.equals(seg)
                    if (setDolbyEnabled(mDolbyAudio, DOLBY_STATE_ENABLED.equals(seg))) {   // 0x02869c
                        notifyChange(CONTENT_URI_DOLBY_ACTIVE);   // 0x0286bc
                        return 1;
                    }
                    return 0;
                }

                // ---------------- 原厂默认分支 0x027c0e ----------------
                // EN: // ---------------- stock default branch 0x027c0e ----------------
                default:
                    throw new IllegalStateException("Unsupported updated operation: " + uri);
            }
        } catch (RuntimeException e) {
            // 原厂兜底 catch（0x032b 同一个 handler）：IsSE("Unexpected error on processing: " + uri, e)
            // EN: // stock fallback catch (same handler at 0x032b): IsSE("Unexpected error on processing: " + uri, e)
            throw new IllegalStateException("Unexpected error on processing: " + uri, e);
        }
    }

    /**
     * 原厂 update() 的共享收尾（0x057f~0x05ab）：
     // EN: * stock update() shared epilogue (0x057f~0x05ab):
     * <pre>
     * 0x0580 if-eqz ret, 05ab          ; 只有成功分支才走
     // EN: * 0x0580 if-eqz ret, 05ab          ; only the success branch takes it
     * 0x0582 isProfileSettingsModified(effect, parseInt(seg))
     * 0x058c if-eq 结果, 之前的 modified, 05ab   ; 未变化则跳过
     // EN: * 0x058c if-eq result, previous modified, 05ab   ; skip if unchanged
     * 0x0596 notifyChange(CONTENT_URI_PROFILE_MODIFIED/{seg})
     * </pre>
     */
    private void tailCheckProfileModified(String seg, boolean modifiedBefore) {
        if (isProfileSettingsModified(mDolbyAudio, Integer.parseInt(seg)) != modifiedBefore) {
            notifyChange(CONTENT_URI_PROFILE_MODIFIED.buildUpon()
                    .appendPath(String.valueOf(seg)).build());
        }
    }

    // ==========================================================================
    // 原厂未支持的三操作（P2 §十，异常类型与文案逐字照抄）
    // EN: // the three operations the stock lib does not support (P2 section ten, exception types and text copied verbatim)
    // ==========================================================================
    @Override
    public String getType(Uri uri) {
        throw new IllegalStateException("Unsupported operation: " + uri);
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        throw new IllegalStateException("Unsupported insert operation: " + uri);
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        throw new IllegalStateException("Unsupported delete operation: " + uri);
    }
}
