package com.dolby.dax.dolbyprovider.v5;

import java.io.Serializable;
import java.util.ArrayList;
import java.util.List;

/**
 * 与 APK 内 com.dolby.dax.dolbyprovider.v5.GeqPresetDefinition 同包名、同结构、同 serialVersionUID。
 // EN:  * same package, same structure, same serialVersionUID as com.dolby.dax.dolbyprovider.v5.GeqPresetDefinition inside the APK.
 * 目的：在 provider 里构造等价对象并用 Java 原生序列化生成字节流，
 // EN:  * Goal: construct an equivalent object in the provider and use native Java serialization to produce the byte stream,
 * 让原版 DolbyUI 的 ObjectInputStream.readObject() 能正常反序列化。
 // EN:  * so the original DolbyUI's ObjectInputStream.readObject() can deserialize it normally.
 *
 * 字段顺序（Java 序列化按字段名字典序写入）：gains, id, maxGain, minGain, name
 // EN:  * Field order (Java serialization writes fields in lexicographic name order): gains, id, maxGain, minGain, name
 * 构造签名对齐：<init>(String name, Integer id, Integer maxGain, Integer minGain, List gains)
 // EN:  * Constructor signature aligned: <init>(String name, Integer id, Integer maxGain, Integer minGain, List gains)
 */
public class GeqPresetDefinition implements Serializable {
    private static final long serialVersionUID = 1L;

    private final ArrayList gains;
    private Integer id;
    private Integer maxGain;
    private Integer minGain;
    private String name;

    public GeqPresetDefinition() {
        this.gains = new ArrayList();
    }

    public GeqPresetDefinition(String name, Integer id, Integer maxGain, Integer minGain, List gains) {
        this.name = name;
        this.id = id;
        this.maxGain = maxGain;
        this.minGain = minGain;
        this.gains = (gains == null) ? new ArrayList() : new ArrayList(gains);
    }

    public List getGains() { return gains; }
    public Integer getId() { return id; }
    public Integer getMaxGain() { return maxGain; }
    public Integer getMinGain() { return minGain; }
    public String getName() { return name; }

    public void setId(Integer v) { this.id = v; }
    public void setMaxGain(Integer v) { this.maxGain = v; }
    public void setMinGain(Integer v) { this.minGain = v; }
    public void setName(String v) { this.name = v; }

    public void addGain(Integer g) { this.gains.add(g); }
}
