package com.dolby.dax.dolbyprovider.v6;

import java.util.List;

/**
 * 与 APK 内 com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition 同包名/同结构：
 // EN:  * same package/same structure as com.dolby.dax.dolbyprovider.v6.GeqPresetDefinition inside the APK:
 * 继承 v5、无实例字段、serialVersionUID = 1L。
 // EN:  * extends v5, no instance fields, serialVersionUID = 1L.
 *
 * 为什么必须有这个类：APK 的 State.getCustomGeqPresets 用 v6.fromBytes() 反序列化后
 // EN:  * Why this class is required: the APK's State.getCustomGeqPresets deserializes with v6.fromBytes() and then
 * 立刻 check-cast 到 v6 类型。若流里写的是 v5 描述符，cast 抛 ClassCastException
 // EN:  * immediately check-casts to the v6 type. If the stream carries a v5 descriptor, the cast throws ClassCastException
 * （只 catch IOException/ClassNotFoundException），导致整体回退到 app 默认值 —— 这就是
 // EN:  * (only IOException/ClassNotFoundException is caught), causing a full fallback to the app defaults — this is
 * “滑块全在最高处”的根因。
 // EN:  * the root cause of "all sliders at the top".
 */
public class GeqPresetDefinition extends com.dolby.dax.dolbyprovider.v5.GeqPresetDefinition {
    private static final long serialVersionUID = 1L;

    public GeqPresetDefinition() {
        super();
    }

    public GeqPresetDefinition(String name, Integer id, Integer maxGain, Integer minGain, List gains) {
        super(name, id, maxGain, minGain, gains);
    }
}
