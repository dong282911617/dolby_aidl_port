package com.dolby.daxservice;

import android.net.LocalSocket;
import android.net.LocalSocketAddress;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.io.OutputStream;

/**
 * com.dolby.daxservice.DolbyDaemon —— 把原厂 {@link DolbyAudioEffect}（1:1 移植，未修改）
 // EN:  * com.dolby.daxservice.DolbyDaemon — takes the stock {@link DolbyAudioEffect} (ported 1:1, unmodified)
 * 搬进 root 的 app_process 里执行的守护进程。
 // EN:  * and runs it as a daemon inside a root app_process.
 *
 * 为什么需要它（实测事实）：
 // EN:  * Why needed (measured fact):
 *   普通 app 进程里 AudioEffect.EFFECT_TYPE_NULL / setParameter(int,byte[]) /
 // EN:  *   in a normal app process AudioEffect.EFFECT_TYPE_NULL / setParameter(int,byte[]) /
 *   getParameter(int,byte[]) 被 framework 标 hiddenapi BLOCKED，一调就 NoSuchFieldError；
 // EN:  *   getParameter(int,byte[]) are marked hiddenapi BLOCKED by the framework, any call gives NoSuchFieldError;
 *   同样的 dex 在 root 的 app_process 里创建 AudioEffect + uuid 完全正常（hasControl = true）。
 // EN:  *   the same dex in a root app_process creates AudioEffect + uuid perfectly (hasControl = true).
 *   所以本类只负责「建原厂实例 + 按行收发」，音频语义 100% 留在 DolbyAudioEffect 里。
 // EN:  *   So this class only "creates the stock instance + reads/writes line by line", 100% of the audio semantics stay in DolbyAudioEffect.
 *
 * 协议（单行文本，字段以单个空格分隔，第一个字段 = 方法名，其余 = 参数）：
 // EN:  * Protocol (single-line text, fields separated by one space, first field = method name, the rest = arguments):
 *   请求：<method> [arg ...]            多值参数（int[]）用逗号分隔
 // EN:  *   request: <method> [arg ...]            multi-value arguments (int[]) comma separated
 *   响应：OK | OK <值> | ERR <异常类>: <message>
 // EN:  *   response: OK | OK <value> | ERR <exception class>: <message>
 *   布尔入参接受 1/0/true/false，布尔返回值用 1/0，int[] 返回值用逗号分隔。
 // EN:  *   boolean input accepts 1/0/true/false, boolean return uses 1/0, int[] return comma separated.
 *   方法名/参数/顺序与原厂 DolbyAudioEffect 逐一对应，另加 restart（= 原厂 restartDolbyInstance）。
 // EN:  *   method names/arguments/order correspond one to one with the stock DolbyAudioEffect, plus restart (= stock restartDolbyInstance).
 *
 * 连接方式（S191 起，S192 换传输层）：
 // EN:  * Connection (S191 on, transport changed in S192):
 *   **dolbyd 是 client，provider 是 server**。root 守护进程不 listen，只反复 connect；
 // EN:  *   **dolbyd is the client, the provider is the server**. The root daemon does not listen, only connects repeatedly;
 *   连上后逐行读请求 / 执行 / 回一行响应，EOF 或异常就关掉连接继续重连。
 // EN:  *   after connecting it reads requests line by line / executes / writes one response line, on EOF or exception closes and reconnects.
 *   传输层是 Linux **abstract namespace** socket，名字固定 "dolbyd"：
 // EN:  *   The transport is a Linux **abstract namespace** socket, fixed name "dolbyd":
 *     LocalSocket.connect(new LocalSocketAddress("dolbyd", Namespace.ABSTRACT))
 *   不再使用文件系统路径 —— 本 ROM 上 provider 的 /data/data/<pkg> 与 root 看到的是两份
 // EN:  *   no more filesystem path — on this ROM the provider's /data/data/<pkg> and what root sees are two
 *   错位视图（root `ls /data/data/ | grep dolby` 看不到该目录，app 自己 bind 同路径却
 // EN:  *   mismatched views (root `ls /data/data/ | grep dolby` cannot see the dir, the app binding the same path gets
 *   EADDRINUSE），文件 socket 必然失败。abstract socket 只在内核 socket 命名空间里，
 // EN:  *   EADDRINUSE), a file socket necessarily fails. An abstract socket only lives in the kernel socket namespace,
 *   不落在任何 mount 上。详见 audit/s190/S191_DAEMON.md 的「传输层」一节。
 // EN:  *   not on any mount. See the "transport layer" section of audit/s190/S191_DAEMON.md.
 *
 * 单线程顺序处理（原厂 setDapParameter/resetProfileSpecificSettings 是 synchronized），
 // EN:  * Single-threaded sequential handling (the stock setDapParameter/resetProfileSpecificSettings are synchronized),
 * 每个请求处理完立即 flush。
 // EN:  * each request is flushed right after handling.
 */
public final class DolbyDaemon {

    private static final String LOG_TAG = "DolbyDaemon";

    /** 传输层地址名：abstract namespace socket，两侧都用这个字面量。 */
    // EN: /** transport address name: abstract namespace socket, both sides use this literal. */
    private static final String SOCKET_NAME = "dolbyd";

    /** 日志/异常里使用的可读地址形式。 */
    // EN: /** readable address form used in logs/exceptions. */
    private static final String ADDRESS = "abstract:@" + SOCKET_NAME;

    /** 原厂实例（原厂 restartDolbyInstance 的 mDolbyAudio 等价物）。 */
    // EN: /** the stock instance (equivalent of mDolbyAudio in the stock restartDolbyInstance). */
    private DolbyAudioEffect mFx;

    public static void main(String[] argv) {
        // argv[0] 只为兼容老启动脚本保留：传输层已改成 abstract namespace（名字固定 "dolbyd"），
        // EN: // argv[0] is kept only for the old start script: the transport moved to abstract namespace (name fixed "dolbyd"),
        // 传进来的文件路径不再使用。给了就说明一句，没给也照常运行。
        // EN: // the file path passed in is no longer used. Log a line if given, run as usual if not.
        if (argv != null && argv.length > 0 && argv[0] != null && argv[0].length() > 0) {
            System.out.println("NOTE: ignoring argv[0]=" + argv[0]
                    + " (transport is linux abstract socket \"" + SOCKET_NAME + "\", not a path)");
            System.out.flush();
        }

        final DolbyDaemon daemon = new DolbyDaemon();

        // ===== V97 项目1：原厂式 AudioServerWatchDog（进程内 binder 死亡监听）=====
        // EN: // ===== V97 item 1: stock-style AudioServerWatchDog (in-process binder death watch) =====
        // 原厂 com.dolby.daxservice.AudioServerWatchDog 的做法：
        // EN: // The stock com.dolby.daxservice.AudioServerWatchDog does:
        //   ServiceManager.getService("media.audio_flinger") -> linkToDeath(DeathRecipient)
        //   死亡回调里 1000ms 后重新 setup；首次 setup 成功不发广播，之后重启才发。
        // EN: //   in the death callback re-setup 1000ms later; no broadcast on the first successful setup, broadcast only on later restarts.
        // 这里只保留"死亡 -> 重建 effect"的语义，广播改成进程内直接调用。
        // EN: // Here only the "death -> rebuild effect" semantics is kept, the broadcast becomes a direct in-process call.
        daemon.startAfDog();

        // ===== 构造失败不再 System.exit(1) =====
        // EN: // ===== constructor failure no longer System.exit(1) =====
        // 原厂 daxService 是系统服务，AMS 会兜底重启；我们只有 supervisor，
        // EN: // the stock daxService is a system service, AMS restarts it as a fallback; we only have a supervisor,
        // 进程自杀会导致 effect 长时间缺失。改成每秒重试（本实现唯一偏离原厂之处）。
        // EN: // a self-kill leaves the effect missing for a long time. Changed to retry every second (the only deviation from stock here).
        daemon.initEffectWithRetry();

        int pid = android.os.Process.myPid();
        System.out.println("DOLBYD READY pid=" + pid + " (af-dog attached)");
        System.out.flush();
        android.util.Log.i(LOG_TAG, "DOLBYD READY pid=" + pid + " (af-dog attached)");

        // V98：serve() 必须在触发 provider 之前已在跑（provider 可能回连本进程）
        // EN: // V98: serve() must already be running before triggering the provider (the provider may call back into this process)
        Thread serveThread = new Thread(new Runnable() {
            @Override public void run() { daemon.serve(); }
        }, "dolbyd-serve");
        serveThread.setDaemon(true);
        serveThread.start();

        // V102-A：不再在 main 里发 restart_dolby。
        // EN: // V102-A: no longer send restart_dolby in main.
        // 参数恢复改由 serve() 每次连上 provider 时异步触发 restore_user_settings
        // EN: // Parameter restore now triggered asynchronously by serve() each time it connects to the provider via restore_user_settings
        // （restart_dolby 会让 provider 重建 proxy/socket，形成循环）。
        // EN: // (restart_dolby makes the provider rebuild the proxy/socket, forming a loop).
    }

    // ================================================================
    // V97 项目1：原厂 AudioServerWatchDog 等价实现
    // EN: // V97 item 1: equivalent of the stock AudioServerWatchDog
    //   原厂（daxService classes.dex）：
    // EN: //   stock (daxService classes.dex):
    //     _setupAudioServerWatchDog: ServiceManager.getService("media.audio_flinger")
    //        -> linkToDeath(DeathRecipient)，失败 1000ms 后重试（无退避）
    // EN: //       -> linkToDeath(DeathRecipient), retry after 1000ms on failure (no backoff)
    //     onAudioFlingerDied: 清空引用 -> rescheduleSetupTask(1000ms)
    // EN: //     onAudioFlingerDied: clear the reference -> rescheduleSetupTask(1000ms)
    //     setup 成功: 首次只清标志，之后 sendAudioServerRestartedBroadcast
    // EN: //     setup success: first time only clears the flag, afterwards sends the broadcast
    //     收端: release 旧 DolbyAudioEffect -> checkAndInitDolbyInstance -> new(-1,0)
    // EN: //     receiver: release the old DolbyAudioEffect -> checkAndInitDolbyInstance -> new(-1,0)
    //   本实现把广播换成进程内直接调用（我们不是系统服务，收不到该广播）。
    // EN: //   This implementation replaces the broadcast with a direct in-process call (we are not a system service, we cannot receive that broadcast).
    // ================================================================
    private static final String AF_SERVICE = "media.audio_flinger";
    private static final long AF_RETRY_MS = 1000L;      // 原厂固定 1000ms，无指数退避
    // EN: // stock fixed 1000ms, no exponential backoff

    private android.os.Handler mAfHandler;
    private android.os.IBinder mAfBinder;
    private volatile boolean mFirstSetup = true;
    /** V99：provider 的 DolbyEffectProxy 是否已 accept 本进程连接（serve() 连接成功即真）。 */
    // EN: /** V99: whether the provider's DolbyEffectProxy has accepted this process's connection (true once serve() connects). */
    private volatile boolean mProxyAccepted = false;

    private void startAfDog() {
        android.os.HandlerThread t = new android.os.HandlerThread("DaxAfDog");
        t.start();
        mAfHandler = new android.os.Handler(t.getLooper());
        mAfHandler.post(setupAfDog);
    }

    private final Runnable setupAfDog = new Runnable() {
        @Override
        public void run() {
            if (!trySetupAfDog()) {
                android.util.Log.w(LOG_TAG, "DaxAfDog failed to set up watchdog, retry 1s");
                mAfHandler.postDelayed(this, AF_RETRY_MS);
                return;
            }
            mAfHandler.removeCallbacksAndMessages(null);
            if (mFirstSetup) {
                mFirstSetup = false;
                android.util.Log.i(LOG_TAG, "DaxAfDog first setup ok (no broadcast)");
            } else {
                android.util.Log.i(LOG_TAG, "DaxAfDog AudioServer restarted -> recreate effect");
                onAudioServerRestarted();
            }
        }
    };

    private boolean trySetupAfDog() {
        try {
            android.os.IBinder af = android.os.ServiceManager.getService(AF_SERVICE);
            if (af == null) {
                return false;
            }
            af.linkToDeath(new android.os.IBinder.DeathRecipient() {
                @Override
                public void binderDied() {
                    android.util.Log.i(LOG_TAG, "DaxAfDog AudioServer died, reschedule 1s");
                    mAfBinder = null;
                    mAfHandler.postDelayed(setupAfDog, AF_RETRY_MS);
                }
            }, 0);
            mAfBinder = af;
            return true;
        } catch (Throwable t) {
            android.util.Log.w(LOG_TAG, "DaxAfDog linkToDeath failed: " + t);
            return false;
        }
    }

    /** 等价原厂 DaxService$5.onReceive("audio_server_restarted")。 */
    // EN: /** equivalent of the stock DaxService$5.onReceive("audio_server_restarted"). */
    private void onAudioServerRestarted() {
        DolbyAudioEffect old = mFx;
        mFx = null;
        if (old != null) {
            try {
                old.release();
            } catch (Throwable ignore) {
                // 原厂 restartDolbyInstance 同样吞掉 release 异常
                // EN: // the stock restartDolbyInstance also swallows release exceptions
            }
        }
        initEffectWithRetry();
        // V102-A：AF 重启后同样只恢复参数，不发 restart_dolby（照原厂 onDmsServiceInitialized 的 c 步）
        // EN: // V102-A: after an AF restart likewise only restore parameters, do not send restart_dolby (matching step c of the stock onDmsServiceInitialized)
        triggerRestoreAsync();
    }

    /**
     * 构造 DolbyAudioEffect，失败不自杀而是每秒重试。
     // EN:  * Build a DolbyAudioEffect; on failure do not self-kill, retry every second.
     * 原厂 checkAndInitDolbyInstance 用 new DolbyAudioEffect(-1, 0)。
     // EN:  * The stock checkAndInitDolbyInstance uses new DolbyAudioEffect(-1, 0).
     * 唯一偏离原厂之处：原厂构造失败会 abort（有 AMS 兜底），我们只有 supervisor，
     // EN:  * The only deviation from stock: the stock aborts on constructor failure (AMS covers it), we only have a supervisor,
     * 自杀会导致 effect 长时间缺失，所以改成无限重试。
     // EN:  * self-kill would leave the effect missing for a long time, so it is an infinite retry.
     */
    private void initEffectWithRetry() {
        while (true) {
            try {
                mFx = new DolbyAudioEffect(-1, 0);
                android.util.Log.i(LOG_TAG, "effect created (-1,0)");
                return;
            } catch (Throwable t) {
                android.util.Log.w(LOG_TAG, "effect create failed, retry 1s: " + t);
                sleepQuietly(1000L);
            }
        }
    }

    /**
     * V98（照原厂）：effect 就绪后触发 provider 的两个地址，让参数自动下发。
     // EN:  * V98 (same as stock): once the effect is ready, trigger the provider's two addresses so parameters are delivered automatically.
     * 对应原厂 DaxService：
     // EN:  * Corresponding to the stock DaxService:
     *   onDmsServiceInitialized() → ContentResolver.update(.../6/restart_dolby)
     *   DaxService.onCreate → initDaxSettings → loadDaxSettingsForUser(uid)
     *        → ContentResolver.update(.../6/restore_user_settings/<uid>)
     * 我们模块里没有 DaxService，所以由 dolbyd 代它触发。
     // EN:  * Our module has no DaxService, so dolbyd triggers it on its behalf.
     * 重试节奏照原厂 DaxService$2 case 100：1000ms 一次，5 次一轮。
     // EN:  * Retry cadence per the stock DaxService$2 case 100: once per 1000ms, 5 times a round.
     */
    private static final String PROVIDER_BASE =
            "content://com.dolby.daxservice.dolbyprovider";
    private static final int PROVIDER_RETRY = 5;
    private static final long PROVIDER_RETRY_MS = 1000L;

    private void triggerProviderRestore() {
        String[] uris = {
                PROVIDER_BASE + "/6/restart_dolby",
                PROVIDER_BASE + "/6/restore_user_settings/0"
        };
        for (int u = 0; u < uris.length; u++) {
            String uri = uris[u];
            boolean ok = false;
            for (int i = 0; i < PROVIDER_RETRY; i++) {
                if (runContentUpdate(uri)) { ok = true; break; }
                sleepQuietly(PROVIDER_RETRY_MS);
            }
            System.out.println((ok ? "OK " : "FAIL ") + "restore " + uri);
            System.out.flush();
            if (u == 0) {
                // V99：原厂 update() 是同步的、没有 sleep。
                // EN: // V99: the stock update() is synchronous, no sleep.
                // 改为等待「provider 的 DolbyEffectProxy 已 accept dolbyd 连接」这个事件，
                // EN: // Changed to wait for the event "the provider's DolbyEffectProxy has accepted the dolbyd connection",
                // 而不是固定延时（慢机/冷启动会再次丢参数）。超时 5s 后照旧进入 restore。
                // EN: // instead of a fixed delay (a slow device / cold start would lose the parameters again). After 5s timeout proceed to restore as before.
                boolean accepted = waitProxyAccepted(5000L);
                System.out.println("proxy accepted=" + accepted);
                System.out.flush();
            }
        }
    }

    /** 等待 serve() 侧连接成功（= provider 完成 accept），最多 timeoutMs。 */
    // EN: /** wait for serve()'s connection to succeed (= provider finished accept), at most timeoutMs. */
    private boolean waitProxyAccepted(long timeoutMs) {
        long deadline = System.currentTimeMillis() + timeoutMs;
        while (System.currentTimeMillis() < deadline) {
            if (mProxyAccepted) {
                return true;
            }
            sleepQuietly(50L);
        }
        return mProxyAccepted;
    }

    /** dolbyd 无 Context，直接调 shell 的 content 命令（dummy:n: 占位，provider 不读 values）。 */
    // EN: /** dolbyd has no Context, call the shell content command directly (dummy:n: placeholder, the provider does not read values). */
    private boolean runContentUpdate(String uri) {
        try {
            Process p = Runtime.getRuntime().exec(new String[]{
                    "content", "update", "--user", "0",
                    "--uri", uri, "--bind", "dummy:n:"
            });
            int rc = p.waitFor();
            return rc == 0;
        } catch (Throwable t) {
            return false;
        }
    }

    /**
     * V102-A（照原厂 DaxService.initDaxSettings → loadDaxSettingsForUser）：
     // EN:  * V102-A (same as stock DaxService.initDaxSettings -> loadDaxSettingsForUser):
     * 每次新连上 provider 时，只触发 restore_user_settings，不触发 restart_dolby。
     // EN:  * each time a newly connected provider appears, only trigger restore_user_settings, not restart_dolby.
     * - restart_dolby 会让 provider 重建 DolbyEffectProxy/socket，造成循环 → 不再发。
     // EN:  * - restart_dolby makes the provider rebuild DolbyEffectProxy/socket, causing a loop -> no longer sent.
     * - 必须异步：provider 的 update 会经这条 socket 回头调 dolbyd，
     // EN:  * - must be async: the provider's update calls back into dolbyd over this socket,
     *   若在 serve 线程里同步等 content 命令返回，会互相等待死锁。
     // EN:  *   waiting synchronously in the serve thread for the content command to return would deadlock each other.
     * - 重试照 DaxService$2 case 100：1000ms × 5。
     // EN:  * - retry per DaxService$2 case 100: 1000ms x 5.
     * 开关与档位的唯一真相 = SharedPreferences（由 provider 的
     // EN:  * The single source of truth for switches and profiles = SharedPreferences (written by the provider's
     * internalLoadDaxSettingsForUser 写入 effect），本进程不再保存任何副本。
     // EN:  * internalLoadDaxSettingsForUser into effect), this process keeps no copy any more.
     */
    private void triggerRestoreAsync() {
        Thread t = new Thread(new Runnable() {
            @Override
            public void run() {
                String uri = PROVIDER_BASE + "/6/restore_user_settings/0";
                for (int i = 0; i < PROVIDER_RETRY; i++) {
                    if (runContentUpdate(uri)) {
                        System.out.println("OK restore_user_settings (attempt " + (i + 1) + ")");
                        System.out.flush();
                        return;
                    }
                    sleepQuietly(PROVIDER_RETRY_MS);
                }
                System.out.println("FAIL restore_user_settings after " + PROVIDER_RETRY + " tries");
                System.out.flush();
            }
        }, "v102-restore");
        t.setDaemon(true);
        t.start();
    }

    // ================================================================
    // 主循环：单线程、逐连接、逐行（client 模式：连接由本进程主动建立）
    // EN: // main loop: single-threaded, per connection, per line (client mode: the connection is established by this process)
    // ================================================================
    private void serve() {
        boolean announced = false;
        while (true) {
            LocalSocket sock = null;
            try {
                sock = new LocalSocket();
                sock.connect(new LocalSocketAddress(
                        SOCKET_NAME, LocalSocketAddress.Namespace.ABSTRACT));
            } catch (Throwable t) {
                // provider 还没起（或刚重启）：这是正常状态，安静等 500ms 再连
                // EN: // provider not up yet (or just restarted): normal state, quietly wait 500ms and connect again
                closeQuietly(sock);
                if (announced) {
                    System.out.println("ERR: connect " + ADDRESS + ": "
                            + t.getClass().getName() + ": " + t.getMessage());
                    System.out.flush();
                    announced = false;
                }
                sleepQuietly(RECONNECT_DELAY_MS);
                continue;
            }

            announced = true;
            System.out.println("DOLBYD connected " + ADDRESS);
            System.out.flush();
            android.util.Log.i(LOG_TAG, "DOLBYD connected " + ADDRESS);
            // V99：provider 的 DolbyEffectProxy 已 accept 连接 → 可以安全触发 restore
            // EN: // V99: the provider's DolbyEffectProxy has accepted the connection -> safe to trigger restore
            mProxyAccepted = true;
            // V102-A：每次新连上就异步触发 restore_user_settings（唯一真相 = prefs）
            // EN: // V102-A: on each new connection trigger restore_user_settings asynchronously (single truth = prefs)
            triggerRestoreAsync();

            try {
                BufferedReader in = new BufferedReader(
                        new InputStreamReader(sock.getInputStream(), "UTF-8"));
                OutputStream out = sock.getOutputStream();
                String line;
                while ((line = in.readLine()) != null) {
                    if (line.length() == 0) {
                        continue;
                    }
                    out.write((handle(line) + "\n").getBytes("UTF-8"));
                    out.flush();
                }
            } catch (Throwable t) {
                // 连接级异常不影响守护进程，关掉连接后重连
                // EN: // connection-level exceptions do not affect the daemon, close the connection and reconnect
                System.out.println("ERR: io " + t.getClass().getName() + ": " + t.getMessage());
                System.out.flush();
            } finally {
                closeQuietly(sock);
            }

            sleepQuietly(RECONNECT_DELAY_MS);
        }
    }

    /** 重连间隔（规格固定 500ms）。 */
    // EN: /** reconnect interval (spec fixed at 500ms). */
    private static final long RECONNECT_DELAY_MS = 20L;   // S204: 500→20ms，避免每次调用等半秒重连
    // EN: // S204: 500->20ms, to avoid a half-second reconnect wait on every call

    private static void sleepQuietly(long ms) {
        try {
            Thread.sleep(ms);
        } catch (InterruptedException ie) {
            Thread.currentThread().interrupt();
        }
    }

    private static void closeQuietly(LocalSocket sock) {
        if (sock == null) {
            return;
        }
        try {
            sock.close();
        } catch (Throwable ignore) {
            // 关闭失败无所谓，下一轮会新建连接
            // EN: // close failure does not matter, the next round creates a new connection
        }
    }

    // ================================================================
    // 请求分发
    // EN: // request dispatch
    // ================================================================
    private String handle(String line) {
        String resp;
        // S195：自愈。audio HAL 重启（或 effect 被回收）后，原厂实例会丢掉控制权，
        // EN: // S195: self-heal. After the audio HAL restarts (or the effect is reclaimed) the stock instance loses control,
        // 此时原厂 helper 的 waitForDolbyControl 会连等 10×100ms 后放弃、参数静默丢弃。
        // EN: // then the stock helper's waitForDolbyControl waits 10x100ms and gives up, silently dropping the parameters.
        // 这里等价原厂 restartDolbyInstance()：release 旧实例 + new DolbyAudioEffect(0,0)。
        // EN: // Here equivalent to the stock restartDolbyInstance(): release the old instance + new DolbyAudioEffect(0,0).
        try {
            if (!line.startsWith("restart")
                    && (mFx == null || !mFx.hasControl())) {
                android.util.Log.w(LOG_TAG, "S195 effect lost control -> restartDolbyInstance");
                DolbyAudioEffect old = mFx;
                mFx = null;
                if (old != null) {
                    try {
                        old.release();
                    } catch (Throwable ignore) {
                        // 原厂 restartDolbyInstance 同样吞掉 release 异常
                        // EN: // the stock restartDolbyInstance also swallows release exceptions
                    }
                }
                mFx = new DolbyAudioEffect(0, 0);
            }
        } catch (Throwable t) {
            return "ERR " + t.getClass().getName() + ": " + t.getMessage();
        }
        try {
            resp = dispatch(line);
        } catch (Throwable t) {
            resp = "ERR " + t.getClass().getName() + ": " + t.getMessage();
        }
        return resp;
    }

    /** 方法名 + 参数 → 原厂同签名调用。 */
    // EN: /** method name + arguments -> call the stock method with the same signature. */
    private String dispatch(String line) throws Exception {
        String[] f = line.split(" ");
        String m = f[0];
        int argc = f.length - 1;

        if ("restart".equals(m)) {
            expect(m, argc, 0);
            // 等价原厂 restartDolbyInstance()：release 旧实例后 new DolbyAudioEffect(0, 0)
            // EN: // equivalent to the stock restartDolbyInstance(): release the old instance then new DolbyAudioEffect(0, 0)
            DolbyAudioEffect old = mFx;
            if (old != null) {
                try {
                    old.release();
                } catch (Throwable ignore) {
                    // 原厂 restartDolbyInstance 里也是 try/catch 吞掉 release 异常后继续建新实例
                    // EN: // in the stock restartDolbyInstance the release exception is also swallowed in try/catch before creating the new instance
                }
            }
            mFx = new DolbyAudioEffect(0, 0);
            return "OK";
        }

        if ("setDsOn".equals(m)) {
            expect(m, argc, 1);
            mFx.setDsOn(bool(f[1]));
            return "OK";
        }
        if ("getDsOn".equals(m)) {
            expect(m, argc, 0);
            return boolOut(mFx.getDsOn());
        }
        if ("setProfile".equals(m)) {
            expect(m, argc, 1);
            mFx.setProfile(intArg(f[1]));
            return "OK";
        }
        if ("getProfile".equals(m)) {
            expect(m, argc, 0);
            return "OK " + mFx.getProfile();
        }
        if ("getNumOfProfiles".equals(m)) {
            expect(m, argc, 0);
            return "OK " + mFx.getNumOfProfiles();
        }
        if ("isMonoSpeaker".equals(m)) {
            expect(m, argc, 0);
            return boolOut(mFx.isMonoSpeaker());
        }

        if ("setIeqPreset".equals(m)) {
            expect(m, argc, 2);
            mFx.setIeqPreset(intArg(f[1]), intArg(f[2]));
            return "OK";
        }
        if ("getIeqPreset".equals(m)) {
            if (argc == 1) {
                return "OK " + mFx.getIeqPreset(intArg(f[1]));
            }
            expect(m, argc, 0);
            return "OK " + mFx.getIeqPreset();
        }

        if ("setDialogEnhancerEnabled".equals(m)) {
            expect(m, argc, 2);
            mFx.setDialogEnhancerEnabled(intArg(f[1]), bool(f[2]));
            return "OK";
        }
        if ("getDialogEnhancerEnabled".equals(m)) {
            if (argc == 1) {
                return boolOut(mFx.getDialogEnhancerEnabled(intArg(f[1])));
            }
            expect(m, argc, 0);
            return boolOut(mFx.getDialogEnhancerEnabled());
        }
        if ("setDialogEnhancerAmount".equals(m)) {
            expect(m, argc, 2);
            mFx.setDialogEnhancerAmount(intArg(f[1]), intArg(f[2]));
            return "OK";
        }
        if ("getDialogEnhancerAmount".equals(m)) {
            expect(m, argc, 1);
            return "OK " + mFx.getDialogEnhancerAmount(intArg(f[1]));
        }

        if ("setSpeakerVirtualizerEnabled".equals(m)) {
            expect(m, argc, 2);
            mFx.setSpeakerVirtualizerEnabled(intArg(f[1]), bool(f[2]));
            return "OK";
        }
        if ("getSpeakerVirtualizerEnabled".equals(m)) {
            if (argc == 1) {
                return boolOut(mFx.getSpeakerVirtualizerEnabled(intArg(f[1])));
            }
            expect(m, argc, 0);
            return boolOut(mFx.getSpeakerVirtualizerEnabled());
        }

        if ("setHeadphoneVirtualizerEnabled".equals(m)) {
            expect(m, argc, 2);
            mFx.setHeadphoneVirtualizerEnabled(intArg(f[1]), bool(f[2]));
            return "OK";
        }
        if ("getHeadphoneVirtualizerEnabled".equals(m)) {
            if (argc == 1) {
                return boolOut(mFx.getHeadphoneVirtualizerEnabled(intArg(f[1])));
            }
            expect(m, argc, 0);
            return boolOut(mFx.getHeadphoneVirtualizerEnabled());
        }

        if ("setVolumeLevelerEnabled".equals(m)) {
            expect(m, argc, 2);
            mFx.setVolumeLevelerEnabled(intArg(f[1]), bool(f[2]));
            return "OK";
        }
        if ("getVolumeLevelerEnabled".equals(m)) {
            expect(m, argc, 1);
            return boolOut(mFx.getVolumeLevelerEnabled(intArg(f[1])));
        }

        if ("setGeqBandGains".equals(m)) {
            expect(m, argc, 2);
            mFx.setGeqBandGains(intArg(f[1]), intArray(f[2]));
            return "OK";
        }
        if ("getGeqBandGains".equals(m)) {
            expect(m, argc, 1);
            return "OK " + intArrayOut(mFx.getGeqBandGains(intArg(f[1])));
        }

        if ("resetProfileSpecificSettings".equals(m)) {
            expect(m, argc, 1);
            mFx.resetProfileSpecificSettings(intArg(f[1]));
            return "OK";
        }
        if ("isProfileSpecificSettingsModified".equals(m)) {
            expect(m, argc, 1);
            return boolOut(mFx.isProfileSpecificSettingsModified(intArg(f[1])));
        }

        if ("setRotationParam".equals(m)) {
            expect(m, argc, 2);
            return "OK " + mFx.setRotationParam(intArg(f[1]), intArg(f[2]));
        }

        if ("hasControl".equals(m)) {
            expect(m, argc, 0);
            return boolOut(mFx.hasControl());
        }
        if ("isInitialized".equals(m)) {
            expect(m, argc, 0);
            return boolOut(mFx.isInitialized());
        }

        throw new UnsupportedOperationException("unknown method: " + m);
    }

    // ================================================================
    // 参数/返回值编解码
    // EN: // argument/return value encoding
    // ================================================================
    private static void expect(String m, int argc, int want) {
        if (argc != want) {
            throw new IllegalArgumentException(
                    m + " expects " + want + " argument(s), got " + argc);
        }
    }

    private static int intArg(String s) {
        return Integer.parseInt(s.trim());
    }

    private static boolean bool(String s) {
        String v = s.trim();
        if ("1".equals(v) || "true".equalsIgnoreCase(v)) {
            return true;
        }
        if ("0".equals(v) || "false".equalsIgnoreCase(v)) {
            return false;
        }
        throw new IllegalArgumentException("bad boolean: " + s);
    }

    private static String boolOut(boolean b) {
        return b ? "OK 1" : "OK 0";
    }

    private static int[] intArray(String s) {
        String v = s.trim();
        if (v.length() == 0) {
            return new int[0];
        }
        String[] parts = v.split(",");
        int[] out = new int[parts.length];
        for (int i = 0; i < parts.length; i++) {
            out[i] = intArg(parts[i]);
        }
        return out;
    }

    private static String intArrayOut(int[] a) {
        if (a == null) {
            return "null";
        }
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < a.length; i++) {
            if (i > 0) {
                sb.append(',');
            }
            sb.append(a[i]);
        }
        return sb.toString();
    }
}
