package com.dolby.daxservice.dolbyprovider;

import android.net.LocalServerSocket;
import android.net.LocalSocket;
import android.util.Log;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;

/**
 * com.dolby.daxservice.dolbyprovider.DolbyEffectProxy —— provider 进程里对 root 守护进程
 // EN:  * com.dolby.daxservice.dolbyprovider.DolbyEffectProxy — inside the provider process, a synchronous proxy to the root daemon
 * dolbyd（com.dolby.daxservice.DolbyDaemon）的同步代理。
 // EN:  * dolbyd (com.dolby.daxservice.DolbyDaemon).
 *
 * 为什么要这一层（背景是实测事实，不是设计偏好）：
 // EN:  * Why this layer (the background is measured fact, not design preference):
 *   原厂 com.dolby.daxservice.DolbyAudioEffect 用的 AudioEffect.EFFECT_TYPE_NULL /
 // EN:  *   the stock com.dolby.daxservice.DolbyAudioEffect's AudioEffect.EFFECT_TYPE_NULL /
 *   setParameter(int,byte[]) / getParameter(int,byte[]) / checkState(String) 在本机 framework
 // EN:  *   setParameter(int,byte[]) / getParameter(int,byte[]) / checkState(String) are hiddenapi BLOCKED in this device's framework
 *   里是 hiddenapi BLOCKED，普通 app 进程一调就是 NoSuchFieldError / NoSuchMethodError；
 // EN:  *   a normal app process calling them gets NoSuchFieldError / NoSuchMethodError;
 *   同样的 dex 在 root 的 app_process 里完全可用。所以实例活在 root 守护进程里，provider
 // EN:  *   the same dex is fully usable in a root app_process. So the instance lives in the root daemon, the provider
 *   只做「同名方法 + 同样参数」的转发。
 // EN:  *   only forwards "same method name + same parameters".
 *
 * 本类的约定（与 S191 规格一致）：
 // EN:  * Contract of this class (same as the S191 spec):
 *   - 方法签名与 DolbyAudioEffect 的对应方法完全一致（同名、同参、同返回类型）；
 // EN:  *   - method signatures identical to DolbyAudioEffect's corresponding methods (same name, same args, same return type);
 *   - 不缓存任何参数、不做任何本地推算：每个读方法都真的走一次 socket；
 // EN:  *   - caches nothing, does no local computation: every read method really does one socket round trip;
 *   - 不做 native、不 exec、不碰文件系统（S192 起用 Linux **abstract namespace** socket）；
 // EN:  *   - no native, no exec, no filesystem (since S192 a Linux **abstract namespace** socket);
 *   - S191 起方向反转：**本类 listen（server），dolbyd 主动 connect（client）**。
 // EN:  *   - since S191 the direction is reversed: **this class listens (server), dolbyd connects (client)**.
 *     S192 起传输层再从「app 私有目录里的文件 socket」换成 abstract namespace（名字 "dolbyd"）：
 // EN:  *     Since S192 the transport also moved from "file socket in the app private dir" to abstract namespace (name "dolbyd"):
 *     本 ROM 上 provider 的 /data/data/<pkg> 与 root 看到的是两份错位视图
 // EN:  *     on this ROM the provider's /data/data/<pkg> and what root sees are two mismatched views
 *     （root `ls /data/data/ | grep dolby` 看不到该目录，app 自己 bind 同路径却 EADDRINUSE），
 // EN:  *     (root `ls /data/data/ | grep dolby` does not see that dir, the app binding the same path itself gets EADDRINUSE),
 *     文件 socket 必然失败。详见 audit/s190/S191_DAEMON.md 的「传输层」一节。
 // EN:  *     so a file socket necessarily fails. See the "transport layer" section of audit/s190/S191_DAEMON.md.
 *   - 无连接时直接 `new LocalServerSocket("dolbyd")`（Android 默认 ABSTRACT）+ accept；
 // EN:  *   - when not connected, directly `new LocalServerSocket("dolbyd")` (Android defaults to ABSTRACT) + accept;
 *     建立连接的总预算 1.5 秒，超时抛
 // EN:  *     total budget for establishing the connection 1.5 seconds, timeout throws
 *     IllegalStateException("dolbyd not connected: abstract:@dolbyd: ...")；
 // EN:  *     IllegalStateException("dolbyd not connected: abstract:@dolbyd: ...");
 *   - 守护进程回 "ERR <异常类>: <message>" 时，按异常类重抛等价异常，保持 provider 侧原有的
 // EN:  *   - when the daemon replies "ERR <exception class>: <message>", rethrow the equivalent exception by class, preserving the provider side's original
 *     异常语义（例如 setIeqPreset 的 IllegalArgumentException 分支）。
 // EN:  *     exception semantics (e.g. the IllegalArgumentException branch of setIeqPreset).
 *
 * 线上协议（每行一条，字段以单个空格分隔）：
 // EN:  * Wire protocol (one line per message, fields separated by a single space):
 *   请求  <method> [arg ...]，int[] 用逗号分隔
 // EN:  *   request  <method> [arg ...], int[] comma separated
 *   响应  OK | OK <值> | ERR <异常类>: <message>
 // EN:  *   response  OK | OK <value> | ERR <exception class>: <message>
 *   布尔用 1/0。
 // EN:  *   boolean uses 1/0.
 */
public class DolbyEffectProxy {

    private static final String TAG = "DolbyEffectProxy";

    /**
     * 传输层地址名：Linux abstract namespace socket，名字固定 "dolbyd"。
     // EN:  * Transport address name: Linux abstract namespace socket, fixed name "dolbyd".
     *
     * S192 起不再用文件系统路径 —— 本 ROM 上 provider 的 /data/data/<pkg> 与 root 视角错位
     // EN:  * Since S192 no more filesystem path — on this ROM the provider's /data/data/<pkg> and the root view are mismatched
     * （root 看不到该目录、app 自己 bind 同一路径却 EADDRINUSE），文件 socket 不可用。
     // EN:  * (root cannot see the dir, the app binding the same path itself gets EADDRINUSE), the file socket is unusable.
     * abstract socket 只存在于内核 socket 命名空间，不落在任何 mount 上，天然绕开这个问题。
     // EN:  * An abstract socket only exists in the kernel socket namespace, lives on no mount, naturally avoids this problem.
     * Android 的 LocalServerSocket(String) 与 LocalSocketAddress(..., ABSTRACT) 默认就是 ABSTRACT。
     // EN:  * Android's LocalServerSocket(String) and LocalSocketAddress(..., ABSTRACT) default to ABSTRACT.
     * 本常量只用于日志/异常文案，不做任何文件操作。
     // EN:  * This constant is only used for logs/exception text, does no file operation.
     */
    public static final String SOCKET_NAME = "dolbyd";

    /** 日志/异常里使用的可读地址形式。 */
    // EN: /** readable address form used in logs/exceptions. */
    private static final String ADDRESS = "abstract:@" + SOCKET_NAME;

    /** 建立连接的总预算：先 connect 失败、再 bind + accept 等待，最坏不超过 1.5 秒。 */
    // EN: /** total budget for establishing a connection: first connect fails, then bind + accept waits, worst case no more than 1.5 seconds. */
    private static final long CONNECT_BUDGET_MS = 1500L;

    /** 已建立连接上单次读写的超时，避免守护进程卡死时永久挂住 provider 的 Binder 线程。 */
    // EN: /** single read/write timeout on an established connection, so a stuck daemon cannot hang the provider's Binder threads forever. */
    private static final int SO_TIMEOUT_MS = 10000;

    private final int mPriority;
    private final int mAudioSession;

    /**
     * 复用的连接。
     // EN:  * the reused connection.
     *
     * 必须 static：provider 进程里同时可能存在多个 DolbyEffectProxy 实例
     // EN:  * Must be static: the provider process may have several DolbyEffectProxy instances at once
     * （mDolbyAudio(0,0) 与 executeDolbyUpdateProcess 里的临时 new DolbyEffectProxy(100,0)），
     // EN:  * (mDolbyAudio(0,0) and the temporary new DolbyEffectProxy(100,0) inside executeDolbyUpdateProcess),
     * 它们是同一个 socket 上的同一条会话。若每个实例各自 bind，就会出现
     // EN:  * they are one session on the same socket. If each instance bound on its own you would get
     * 「A delete + bind → B delete + bind → A 的连接断」的来回抖动；静态共享一条
     // EN:  * "A delete + bind -> B delete + bind -> A's connection breaks" flapping; sharing one connection statically
     * 连接才是这份协议的语义（原厂本来就只有一个 AudioEffect 实例，实例在 dolbyd 里）。
     // EN:  * is what this protocol means (stock has only one AudioEffect instance, living in dolbyd).
     * 所有读写都在 LOCK 内，协议是一问一答，无需流水线。
     // EN:  * All reads/writes are inside LOCK, the protocol is request/reply, no pipelining needed.
     */
    private static final Object LOCK = new Object();
    // S195：进程级常驻监听端。旧写法每次重建 LocalServerSocket 并在 accept 后 close()，
    // EN: // S195: process-level resident listener. The old way rebuilt LocalServerSocket each time and closed it after accept,
    // 实测会留下悬空 LISTEN fd（/proc/net/unix 里 @dolbyd 仍 LISTEN 但无属主），
    // EN: // measured to leave a dangling LISTEN fd (/proc/net/unix still shows @dolbyd LISTEN with no owner),
    // 下一次 bind 直接 EADDRINUSE → 「通一次就再也连不上」。现在只建一次、永不关闭。
    // EN: // the next bind directly gets EADDRINUSE -> "works once then never connects again". Now created once, never closed.
    private static LocalServerSocket sServer;
    private static final java.util.concurrent.LinkedBlockingQueue<LocalSocket> ACCEPTED =
            new java.util.concurrent.LinkedBlockingQueue<LocalSocket>(1);
    private static boolean sAcceptorStarted;
    private static LocalSocket sSock;
    private static OutputStream sOut;
    private static BufferedReader sIn;

    /**
     * 与原厂 new DolbyAudioEffect(priority, audioSession) 同一调用形态。
     // EN:  * Same call shape as stock new DolbyAudioEffect(priority, audioSession).
     * 这里不建实例（实例在守护进程里），只记录参数用于日志；不抛异常，保持原构造器语义
     // EN:  * No instance created here (the instance is in the daemon), only records the arguments for the log; throws nothing, keeping the original constructor semantics
     * （原厂构造器失败是 RuntimeException，由调用方 restartDolbyInstance 决定怎么处理）。
     // EN:  * (a stock constructor failure is a RuntimeException, the caller restartDolbyInstance decides what to do).
     */
    public DolbyEffectProxy(int priority, int audioSession) {
        mPriority = priority;
        mAudioSession = audioSession;
        Log.i(TAG, "use dolbyd " + ADDRESS
                + " priority=" + priority + " session=" + audioSession);
    }

    // ================================================================
    // socket 收发（S191：provider 是 server，dolbyd 是 client）
    // EN: // socket send/receive (S191: the provider is the server, dolbyd is the client)
    // ================================================================

    /**
     * 发一行请求，读一行响应。
     // EN:  * Send one request line, read one response line.
     *
     * 顺序：复用已有连接 → 没有连接就在 abstract "@dolbyd" 上 listen + accept
     // EN:  * Order: reuse an existing connection -> none: listen + accept on abstract "@dolbyd"
     * （client 形态的 dolbyd 每 500ms 连一次）。
     // EN:  * (the client-side dolbyd connects once every 500ms).
     * 建立连接的总预算 CONNECT_BUDGET_MS；拿不到连接抛
     // EN:  * Total budget for establishing CONNECT_BUDGET_MS; if no connection is obtained it throws
     * IllegalStateException("dolbyd not connected: abstract:@dolbyd: ...")。
     // EN:  * IllegalStateException("dolbyd not connected: abstract:@dolbyd: ...").
     * 任何 IO 异常都会关闭并清掉缓存连接，下一次调用重新走一遍。
     // EN:  * Any IO exception closes and clears the cached connection, the next call goes through the whole path again.
     */
    private static String call(String request) {
        synchronized (LOCK) {
            IOException last = null;

            // 1) 复用已建立的连接
            // EN: // 1) reuse the established connection
            if (sSock != null) {
                try {
                    return roundTrip(request);
                } catch (IOException e) {
                    last = e;
                    Log.d(TAG, "cached connection broken, reconnecting: " + e);
                    closeLocked();
                }
            }

            // 2) 重连一次（abstract 上 bind + accept，受同一份 deadline 约束）
            // EN: // 2) reconnect once (bind + accept on the abstract address, under the same deadline)
            long deadline = System.currentTimeMillis() + CONNECT_BUDGET_MS;
            try {
                openLocked(deadline);
                return roundTrip(request);
            } catch (IOException e) {
                last = e;
                closeLocked();
            }
            throw new IllegalStateException("dolbyd not connected: " + ADDRESS + ": " + last);
        }
    }

    /** 在已建立连接上写一行、读一行（调用方持有 LOCK）。 */
    // EN: /** write one line, read one line on an established connection (caller holds LOCK). */
    private static String roundTrip(String request) throws IOException {
        sOut.write((request + "\n").getBytes("UTF-8"));
        sOut.flush();
        String line = sIn.readLine();
        if (line == null) {
            throw new IOException("dolbyd closed connection without reply");
        }
        return line;
    }

    /** 在 abstract "@dolbyd" 上 listen + accept 一条连接（调用方持有 LOCK）。 */
    // EN: /** listen + accept one connection on abstract "@dolbyd" (caller holds LOCK). */
    private static void openLocked(long deadline) throws IOException {
        // LocalServerSocket(String) 默认 Namespace.ABSTRACT：不创建文件、不涉及 mount namespace。
        // EN: // LocalServerSocket(String) defaults to Namespace.ABSTRACT: creates no file, does not involve the mount namespace.
        // S195：只建一次并常驻；连接断了只关连接，不重建监听端。
        // EN: // S195: created once and resident; on connection loss close only the connection, do not rebuild the listener.
        if (sServer == null) {
            sServer = new LocalServerSocket(SOCKET_NAME);
        }
        if (!sAcceptorStarted) {
            sAcceptorStarted = true;
            startAcceptorLocked();
        }
        long remain = deadline - System.currentTimeMillis();
        LocalSocket sock;
        try {
            sock = ACCEPTED.poll(remain > 0 ? remain : 1,
                    java.util.concurrent.TimeUnit.MILLISECONDS);
        } catch (InterruptedException ie) {
            Thread.currentThread().interrupt();
            sock = null;
        }
        if (sock == null) {
            throw new IOException("timeout after " + CONNECT_BUDGET_MS
                    + "ms waiting for dolbyd on " + ADDRESS);
        }
        adoptLocked(sock);
    }

    /** 常驻 accept 线程：把连进来的客户端塞进 ACCEPTED（容量 1，新的顶掉旧的）。 */
    // EN: /** resident accept thread: pushes connected clients into ACCEPTED (capacity 1, new replaces old). */
    private static void startAcceptorLocked() {
        Thread t = new Thread(new Runnable() {
            @Override
            public void run() {
                while (true) {
                    LocalSocket s;
                    try {
                        s = sServer.accept();
                    } catch (Throwable e) {
                        Log.w(TAG, "accept loop stopped: " + e);
                        return;
                    }
                    // S208 修复：**不要**在这里主动关闭旧连接。
                    // EN: // S208 fix: do **not** actively close the old connection here.
                    // 实测：daemon 是长连接客户端，每次 accept 新连接就把旧连接 close 掉，
                    // EN: // Measured: the daemon is a long-lived client; closing the old connection on every new accept
                    // 会让 daemon 之后每次写回复都 Broken pipe（日志疯狂刷），
                    // EN: // makes every later write of the reply a Broken pipe (log spam),
                    // provider 侧也会读到 EOF 而误判"连接断了"。
                    // EN: // and the provider side reads EOF and wrongly thinks "connection broke".
                    // 现在：队列里已有连接就先把新连接挂起等消费；只有消费端主动 close 才断开。
                    // EN: // Now: if the queue already holds a connection, park the new one until consumed; only the consumer's close disconnects.
                    if (!ACCEPTED.offer(s)) {
                        // 队列满（消费端还没取走）—— 说明当前没有活跃调用，
                        // EN: // Queue full (consumer has not taken it yet) — means no active call right now,
                        // 此时旧连接已失效，关掉它给新连接让位是安全的。
                        // EN: // the old connection is already dead, closing it to make way for the new one is safe.
                        LocalSocket stale = ACCEPTED.poll();
                        if (stale != null) {
                            try {
                                stale.close();
                            } catch (IOException ignore) {
                                // 忽略
                                // EN: // ignore
                            }
                        }
                        if (!ACCEPTED.offer(s)) {
                            try {
                                s.close();
                            } catch (IOException ignore) {
                                // 仍放不进就丢弃
                                // EN: // still does not fit -> drop
                            }
                        }
                    }
                }
            }
        }, "dolbyd-accept");
        t.setDaemon(true);
        t.start();
    }

    /**
     * 在 deadline 之前 accept 一条连接。LocalServerSocket.accept() 没有超时参数，
     // EN:  * accept one connection before the deadline. LocalServerSocket.accept() has no timeout parameter,
     * 所以放进守护线程执行，本线程按剩余预算 join；超时就关掉 listen fd 让 accept 退出。
     // EN:  * so run it in a daemon thread, this thread joins by the remaining budget; on timeout close the listen fd so accept exits.
     */
    private static LocalSocket acceptWithin(LocalServerSocket server, long deadline)
            throws IOException {
        final LocalServerSocket srv = server;
        final AcceptResult res = new AcceptResult();
        Thread acceptor = new Thread(new Runnable() {
            @Override
            public void run() {
                try {
                    res.socket = srv.accept();
                } catch (Throwable t) {
                    res.error = t;
                }
            }
        }, "dolbyd-accept");
        acceptor.setDaemon(true);
        acceptor.start();

        long remain = deadline - System.currentTimeMillis();
        if (remain > 0) {
            try {
                acceptor.join(remain);
            } catch (InterruptedException ie) {
                Thread.currentThread().interrupt();
            }
        }
        if (res.socket != null) {
            return res.socket;
        }

        // 超时或 accept 失败：放掉 listen fd 让 accept 线程退出，顺手清掉可能刚 accept 到的连接
        // EN: // timeout or accept failure: release the listen fd so the accept thread exits, and clear any just-accepted connection
        try {
            srv.close();
        } catch (IOException ignore) {
            // 关闭失败无所谓
            // EN: // close failure does not matter
        }
        try {
            acceptor.join(50);
        } catch (InterruptedException ie) {
            Thread.currentThread().interrupt();
        }
        if (res.socket != null) {
            try {
                res.socket.close();
            } catch (IOException ignore) {
                // 关闭失败无所谓
                // EN: // close failure does not matter
            }
        }
        String why = (res.error != null) ? res.error.toString() : "no dolbyd client connected";
        throw new IOException("timeout after " + CONNECT_BUDGET_MS + "ms waiting for dolbyd on "
                + ADDRESS + " (" + why + ")");
    }

    /** accept 线程与调用线程之间传递结果的容器。 */
    // EN: /** container passing the result between the accept thread and the calling thread. */
    private static final class AcceptResult {
        volatile LocalSocket socket;
        volatile Throwable error;
    }

    /** 接管一条连接：设读超时、缓存流（调用方持有 LOCK）。 */
    // EN: /** take over a connection: set the read timeout, cache the streams (caller holds LOCK). */
    private static void adoptLocked(LocalSocket sock) throws IOException {
        try {
            sock.setSoTimeout(SO_TIMEOUT_MS);
        } catch (IOException e) {
            // 个别平台不支持：不设超时只是退化成阻塞读，不影响协议
            // EN: // some platforms do not support it: not setting the timeout just degrades to a blocking read, does not affect the protocol
            Log.d(TAG, "setSoTimeout unsupported: " + e);
        }
        sSock = sock;
        sOut = sock.getOutputStream();
        sIn = new BufferedReader(new InputStreamReader(sock.getInputStream(), "UTF-8"));
    }

    /** 关闭并清掉缓存连接（调用方持有 LOCK）。 */
    // EN: /** close and clear the cached connection (caller holds LOCK). */
    private static void closeLocked() {
        LocalSocket sock = sSock;
        sSock = null;
        sOut = null;
        sIn = null;
        if (sock != null) {
            try {
                sock.close();
            } catch (IOException ignore) {
                // 关闭失败无所谓，下一次调用会重连
                // EN: // close failure does not matter, the next call will reconnect
            }
        }
    }

    /** void 方法：期望 "OK"。 */
    // EN: /** void method: expects "OK". */
    private void callVoid(String request) {
        parse(call(request));   // 丢弃返回值，ERR 会抛
        // EN: // discard the return value, ERR is thrown
    }

    /** 有返回值的方法：返回 "OK <值>" 里的值部分。 */
    // EN: /** method with a return value: returns the value part of "OK <value>". */
    private String callValue(String request) {
        return parse(call(request));
    }

    /** 解析响应；返回 null 表示 "OK"（无值）。 */
    // EN: /** parse the response; returning null means "OK" (no value). */
    private static String parse(String response) {
        if ("OK".equals(response)) {
            return null;
        }
        if (response.startsWith("OK ")) {
            return response.substring(3);
        }
        if (response.startsWith("ERR ")) {
            throw toException(response.substring(4));
        }
        throw new IllegalStateException("dolbyd bad reply: " + response);
    }

    /** "ERR <异常类>: <message>" → 等价异常，保持 provider 侧原有 catch 语义。 */
    // EN: /** "ERR <exception class>: <message>" -> equivalent exception, keeping the provider side's original catch semantics. */
    private static RuntimeException toException(String body) {
        int sep = body.indexOf(": ");
        String cls = (sep < 0) ? body : body.substring(0, sep);
        String msg = (sep < 0) ? null : body.substring(sep + 2);
        if ("null".equals(msg)) {
            msg = null;
        }
        if (cls.endsWith("IllegalArgumentException")) {
            return new IllegalArgumentException(msg);
        }
        if (cls.endsWith("UnsupportedOperationException")) {
            return new UnsupportedOperationException(msg);
        }
        if (cls.endsWith("IllegalStateException")) {
            return new IllegalStateException(msg);
        }
        if (cls.endsWith("NullPointerException")) {
            return new NullPointerException(msg);
        }
        if (cls.endsWith("ArrayIndexOutOfBoundsException")) {
            return new ArrayIndexOutOfBoundsException(msg);
        }
        if (cls.endsWith("SecurityException")) {
            return new SecurityException(msg);
        }
        return new IllegalStateException(cls + ": " + msg);
    }

    private static String b(boolean v) {
        return v ? "1" : "0";
    }

    private static boolean toBool(String s) {
        return "1".equals(s) || "true".equalsIgnoreCase(s);
    }

    private static int toInt(String s) {
        return Integer.parseInt(s.trim());
    }

    private static int[] toIntArray(String s) {
        if (s == null || s.length() == 0 || "null".equals(s)) {
            return new int[0];
        }
        String[] parts = s.split(",");
        int[] out = new int[parts.length];
        for (int i = 0; i < parts.length; i++) {
            out[i] = toInt(parts[i]);
        }
        return out;
    }

    private static String str(int[] a) {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < a.length; i++) {
            if (i > 0) {
                sb.append(',');
            }
            sb.append(a[i]);
        }
        return sb.toString();
    }

    // ================================================================
    // 与 DolbyAudioEffect 同名同参的转发（顺序即原厂方法顺序）
    // EN: // forwarding with the same name and arguments as DolbyAudioEffect (order = stock method order)
    // ================================================================

    /** DolbyAudioEffect.setDsOn(boolean) */
    public void setDsOn(boolean on) {
        callVoid("setDsOn " + b(on));
    }

    /** DolbyAudioEffect.getDsOn() */
    public boolean getDsOn() {
        return toBool(callValue("getDsOn"));
    }

    /** DolbyAudioEffect.setProfile(int) */
    public void setProfile(int profile) {
        callVoid("setProfile " + profile);
    }

    /** DolbyAudioEffect.getProfile() */
    public int getProfile() {
        return toInt(callValue("getProfile"));
    }

    /** DolbyAudioEffect.getNumOfProfiles() */
    public int getNumOfProfiles() {
        return toInt(callValue("getNumOfProfiles"));
    }

    /** DolbyAudioEffect.isMonoSpeaker() */
    public boolean isMonoSpeaker() {
        return toBool(callValue("isMonoSpeaker"));
    }

    /** DolbyAudioEffect.setIeqPreset(int profile, int preset) */
    public void setIeqPreset(int profile, int preset) {
        callVoid("setIeqPreset " + profile + " " + preset);
    }

    /** DolbyAudioEffect.getIeqPreset() */
    public int getIeqPreset() {
        return toInt(callValue("getIeqPreset"));
    }

    /** DolbyAudioEffect.getIeqPreset(int profile) */
    public int getIeqPreset(int profile) {
        return toInt(callValue("getIeqPreset " + profile));
    }

    /** DolbyAudioEffect.setDialogEnhancerEnabled(int profile, boolean value) */
    public void setDialogEnhancerEnabled(int profile, boolean value) {
        callVoid("setDialogEnhancerEnabled " + profile + " " + b(value));
    }

    /** DolbyAudioEffect.getDialogEnhancerEnabled() */
    public boolean getDialogEnhancerEnabled() {
        return toBool(callValue("getDialogEnhancerEnabled"));
    }

    /** DolbyAudioEffect.getDialogEnhancerEnabled(int profile) */
    public boolean getDialogEnhancerEnabled(int profile) {
        return toBool(callValue("getDialogEnhancerEnabled " + profile));
    }

    /** DolbyAudioEffect.setDialogEnhancerAmount(int profile, int amount) */
    public void setDialogEnhancerAmount(int profile, int amount) {
        callVoid("setDialogEnhancerAmount " + profile + " " + amount);
    }

    /** DolbyAudioEffect.getDialogEnhancerAmount(int profile) */
    public int getDialogEnhancerAmount(int profile) {
        return toInt(callValue("getDialogEnhancerAmount " + profile));
    }

    /** DolbyAudioEffect.setSpeakerVirtualizerEnabled(int profile, boolean value) */
    public void setSpeakerVirtualizerEnabled(int profile, boolean value) {
        callVoid("setSpeakerVirtualizerEnabled " + profile + " " + b(value));
    }

    /** DolbyAudioEffect.getSpeakerVirtualizerEnabled() */
    public boolean getSpeakerVirtualizerEnabled() {
        return toBool(callValue("getSpeakerVirtualizerEnabled"));
    }

    /** DolbyAudioEffect.getSpeakerVirtualizerEnabled(int profile) */
    public boolean getSpeakerVirtualizerEnabled(int profile) {
        return toBool(callValue("getSpeakerVirtualizerEnabled " + profile));
    }

    /** DolbyAudioEffect.setHeadphoneVirtualizerEnabled(int profile, boolean value) */
    public void setHeadphoneVirtualizerEnabled(int profile, boolean value) {
        callVoid("setHeadphoneVirtualizerEnabled " + profile + " " + b(value));
    }

    /** DolbyAudioEffect.getHeadphoneVirtualizerEnabled() */
    public boolean getHeadphoneVirtualizerEnabled() {
        return toBool(callValue("getHeadphoneVirtualizerEnabled"));
    }

    /** DolbyAudioEffect.getHeadphoneVirtualizerEnabled(int profile) */
    public boolean getHeadphoneVirtualizerEnabled(int profile) {
        return toBool(callValue("getHeadphoneVirtualizerEnabled " + profile));
    }

    /** DolbyAudioEffect.setVolumeLevelerEnabled(int profile, boolean value) */
    public void setVolumeLevelerEnabled(int profile, boolean value) {
        callVoid("setVolumeLevelerEnabled " + profile + " " + b(value));
    }

    /** DolbyAudioEffect.getVolumeLevelerEnabled(int profile) */
    public boolean getVolumeLevelerEnabled(int profile) {
        return toBool(callValue("getVolumeLevelerEnabled " + profile));
    }

    /** DolbyAudioEffect.setGeqBandGains(int profile, int[] gains) */
    public void setGeqBandGains(int profile, int[] gains) {
        callVoid("setGeqBandGains " + profile + " " + str(gains));
    }

    /** DolbyAudioEffect.getGeqBandGains(int profile) */
    public int[] getGeqBandGains(int profile) {
        return toIntArray(callValue("getGeqBandGains " + profile));
    }

    /** DolbyAudioEffect.resetProfileSpecificSettings(int profile) */
    public void resetProfileSpecificSettings(int profile) {
        callVoid("resetProfileSpecificSettings " + profile);
    }

    /** DolbyAudioEffect.isProfileSpecificSettingsModified(int profile) */
    public boolean isProfileSpecificSettingsModified(int profile) {
        return toBool(callValue("isProfileSpecificSettingsModified " + profile));
    }

    /** DolbyAudioEffect.setRotationParam(int param, int value) */
    public int setRotationParam(int param, int value) {
        return toInt(callValue("setRotationParam " + param + " " + value));
    }

    /** DolbyAudioEffect.hasControl() */
    public boolean hasControl() {
        return toBool(callValue("hasControl"));
    }

    /** DolbyAudioEffect.isInitialized() */
    public boolean isInitialized() {
        return toBool(callValue("isInitialized"));
    }

    // ================================================================
    // 生命周期
    // EN: // lifecycle
    // ================================================================

    /**
     * 对应原厂 provider 里 mDolbyAudio.release() 的调用形态（restartDolbyInstance 里那处）。
     // EN:  * Corresponds to the mDolbyAudio.release() call shape in the stock provider (that one in restartDolbyInstance).
     * 实例在守护进程里、跨 provider 生命周期共享，provider 侧销毁它没有意义，故这里不转发
     // EN:  * The instance lives in the daemon and is shared across provider lifetimes, destroying it from the provider side is meaningless, so nothing is forwarded
     * 任何协议（协议里也没有 release；显式重建用守护进程的 restart）。
     // EN:  * here (there is no release in the protocol either; explicit rebuild uses the daemon's restart).
     * 原厂那次 release 包在 try/catch 里，这里保持"不抛异常"。
     // EN:  * The stock release is wrapped in try/catch, kept "throws nothing" here.
     */
    public void release() {
        Log.d(TAG, "release() ignored: dolbyd owns the shared DolbyAudioEffect instance");
    }

    @Override
    public String toString() {
        return "DolbyEffectProxy{dolbyd=" + ADDRESS
                + ", priority=" + mPriority + ", session=" + mAudioSession + "}";
    }
}
