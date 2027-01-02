package app.drawslop;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.os.*;
import android.provider.Settings;
import android.system.*;
import android.util.Log;
import java.io.*;
import java.net.*;
import java.util.*;

/** A newer version, see native/update.h and native/android/update.h: brings it in, looks whether it is the real one, and hands it to Android. Android closes the app to put it in place.
 *  From Android 12 on that goes without a question once the person allowed the app to do it; before that Android asks each time. */
class Update {
    static native void begin(String own, String room, boolean self, String list);
    static native void part(int percent);
    static native void state(int s);
    // The numbers of native/update.h.
    static final int LOST = 6, ASKED = 8, PUTTING = 9, FULL = 10, STOPPED = 12, REFUSED = 13, HALTED = 15;
    static final long LONGEST = 3 * 60 * 1000; // no word from Android for so long: it will not come
    static Context app; // null in a process that Android only started to tell that the new version is there
    static File room;
    static final Handler ui = new Handler(Looper.getMainLooper());

    /** Before the app's own part begins. list: for a test, the name of a file beside the drawings that is read instead of the one on the website. */
    static void ready(Main m, File docs, String list) {
        app = m.getApplicationContext(); room = new File(app.getCacheDir(), "update"); room.mkdirs(); tidy(app);
        String own = "?"; try { own = app.getPackageManager().getPackageInfo(app.getPackageName(), 0).versionName; } catch (PackageManager.NameNotFoundException e) { Log.w("drawslop", e); }
        File l = list == null ? null : new File(docs, new File(list).getName());
        begin(own, room.getPath(), self(app), l != null && l.isFile() ? l.getPath() : "");
    }
    /** What came in is only needed until Android has it. */
    static void tidy(Context c) {
        File[] old = new File(c.getCacheDir(), "update").listFiles(); if (old != null) for (File f : old) f.delete();
        drop(c);
    }
    static void drop(Context c) {
        PackageInstaller i = c.getPackageManager().getPackageInstaller();
        for (PackageInstaller.SessionInfo s : i.getMySessions()) try { i.abandonSession(s.getSessionId()); } catch (RuntimeException e) { Log.w("drawslop", e); }
    }

    // ---- who renews this app
    /** Not one that is made to be tried out, and not one that a shop brought: that shop has its own, signed by it perhaps, and renews it. */
    static boolean self(Context c) {
        if ((c.getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0 || !"app.drawslop".equals(c.getPackageName())) return false;
        try {
            InstallSourceInfo s = c.getPackageManager().getInstallSourceInfo(c.getPackageName());
            if (Build.VERSION.SDK_INT >= 33 && s.getPackageSource() == PackageInstaller.PACKAGE_SOURCE_STORE) return false;
            return byHand(c.getPackageName(), s.getInstallingPackageName());
        } catch (PackageManager.NameNotFoundException | RuntimeException e) { Log.w("drawslop", e); return false; }
    }
    /** An APK that somebody opened comes in through Android's own screen for that (every maker calls it ...packageinstaller), or from a computer; later ones through the app itself. */
    static boolean byHand(String me, String by) { return by == null || by.equals(me) || by.equals("com.android.shell") || by.endsWith("packageinstaller"); }
    /** Shows the app in the shop it came from. 0: there is none, or it can't. */
    static int shop() {
        try {
            String by = app.getPackageManager().getInstallSourceInfo(app.getPackageName()).getInstallingPackageName(); if (byHand(app.getPackageName(), by)) return 0;
            app.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=" + app.getPackageName())).setPackage(by).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); return 1;
        } catch (PackageManager.NameNotFoundException | RuntimeException e) { Log.w("drawslop", e); return 0; }
    }

    // ---- bringing it in, on a thread of the app
    static volatile int why; static volatile boolean no; static volatile URLConnection line;
    static int why() { return why; }
    /** Stops what is coming in, also when nothing comes any more. */
    static int halt() { no = true; URLConnection c = line; if (c instanceof HttpURLConnection) ((HttpURLConnection) c).disconnect(); return 1; }
    /** Brings an address into a file, or without one gives what is there. null: it did not work, and why() tells why. */
    static byte[] bring(String url, String file) {
        why = LOST; no = false; boolean keep = !file.isEmpty(), ok = false; File f = new File(file);
        try {
            URLConnection c = new URL(url).openConnection(); line = c; c.setConnectTimeout(15000); c.setReadTimeout(30000); c.setUseCaches(false);
            // Android would name the tablet and its version here. That is nobody's business.
            c.setRequestProperty("User-Agent", "Drawslop"); c.setRequestProperty("Accept-Encoding", "identity");
            if (c instanceof HttpURLConnection && ((HttpURLConnection) c).getResponseCode() != 200) throw new IOException("answer " + ((HttpURLConnection) c).getResponseCode());
            long all = c.getContentLengthLong(), n = 0;
            // Android needs a place for it as well, next to this one.
            if (keep && room.getUsableSpace() < 2 * Math.max(all, 0) + (16 << 20)) { why = FULL; Log.w("drawslop", "update: no room for " + all); return null; }
            part(0);
            ByteArrayOutputStream text = new ByteArrayOutputStream();
            try (InputStream i = c.getInputStream(); OutputStream o = keep ? new FileOutputStream(f) : text) {
                byte[] b = new byte[1 << 16];
                for (int k; (k = i.read(b)) > 0; ) {
                    if (no) throw new IOException("stopped");
                    n += k; if (n > (keep ? 1L << 29 : 1L << 20)) throw new IOException("far too long");
                    o.write(b, 0, k); if (keep && all > 0) part((int) (n * 100 / all));
                }
            }
            if (no) throw new IOException("stopped"); if (all > 0 && n != all) throw new IOException("only " + n + " of " + all);
            ok = true; Log.i("drawslop", "update: " + (keep ? "came in, " + n + " bytes" : "the list was read")); return text.toByteArray();
        } catch (IOException | RuntimeException e) {
            why = no ? HALTED : full(e) ? FULL : LOST; Log.w("drawslop", "update: " + e); return null;
        } finally {
            URLConnection c = line; line = null; if (c instanceof HttpURLConnection) ((HttpURLConnection) c).disconnect();
            if (keep && !ok) f.delete();
        }
    }
    static boolean full(Throwable e) { for (; e != null; e = e.getCause()) if (e instanceof ErrnoException && ((ErrnoException) e).errno == OsConstants.ENOSPC) return true; return false; }
    static String sum(String file) throws IOException { try (InputStream i = new FileInputStream(file)) { return Main.hex(Main.sum(i)); } }
    /** This very app, newer, signed with the key of the one that runs, and not one for trying out. Android looks at the key again itself. */
    static boolean real(String file) {
        try {
            PackageManager p = app.getPackageManager(); int how = PackageManager.GET_SIGNING_CERTIFICATES | PackageManager.GET_SIGNATURES;
            PackageInfo n = p.getPackageArchiveInfo(file, how), me = p.getPackageInfo(app.getPackageName(), how);
            String bad = n == null ? "it can not be read" : !me.packageName.equals(n.packageName) ? "another app" : n.getLongVersionCode() <= me.getLongVersionCode() ? "not newer" : n.applicationInfo != null && (n.applicationInfo.flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0 ? "for trying out only" : keys(n).isEmpty() || !keys(n).equals(keys(me)) ? "another key" : null;
            if (bad != null) Log.w("drawslop", "update: refused, " + bad); return bad == null;
        } catch (PackageManager.NameNotFoundException | RuntimeException e) { Log.w("drawslop", e); return false; }
    }
    static Set<Signature> keys(PackageInfo p) { Signature[] s = p.signingInfo != null ? p.signingInfo.getApkContentsSigners() : p.signatures; return s == null ? new HashSet<>() : new HashSet<>(Arrays.asList(s)); }

    // ---- putting it in place, on the thread of the screen
    static File next; // what is to be put in place
    static boolean shown, toSwitch, asking; // shown: the app is in front. toSwitch: the person is at the switch. asking: Android's own question is on the screen
    static volatile int current = -1; // the one Android has. Also of one that was given up it still says that it ended
    static Intent question; // it waits until the app is in front
    static AlertDialog cover;
    static final Runnable late = () -> end(REFUSED, "no answer");

    /** The drawing is saved by now. */
    static boolean put(String file) {
        File f = new File(file); if (!f.isFile()) return false;
        ui.post(() -> { next = f; if (allowed()) go(); else explain(); }); return true;
    }
    static boolean allowed() { return app.getPackageManager().canRequestPackageInstalls(); }
    /** Android only takes an app from another one when that is switched on for it, once. */
    static void explain() {
        state(ASKED);
        new AlertDialog.Builder(Main.now).setTitle("Let Drawslop update itself").setMessage("Switch on “Allow from this source” on the next page, and go back: you only do this once.")
            .setPositiveButton("Show the switch", (d, i) -> {
                try { toSwitch = true; Main.now.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + app.getPackageName()))); }
                catch (RuntimeException e) { toSwitch = false; end(REFUSED, "no page with the switch: " + e); }
            })
            .setNeutralButton("Website", (d, i) -> { end(STOPPED, "the website instead"); Main.now.page("https://drawslop.pages.dev"); })
            .setNegativeButton("Cancel", (d, i) -> end(STOPPED, "not now")).setOnCancelListener(d -> end(STOPPED, "not now")).show();
    }
    /** The app came in front, or is there no more. */
    static void front(Main m, boolean on) {
        if (m != Main.now) return;
        shown = on; if (!on || app == null) return;
        if (toSwitch) { toSwitch = false; if (allowed()) go(); else end(STOPPED, "the switch is still off"); }
        else if (question != null) ask();
        // Back from Android's question: a yes is only heard of by being closed.
        else if (asking) { asking = false; putting(); }
    }
    static void ask() {
        Intent q = question; question = null; asking = true; uncover();
        try { state(ASKED); Main.now.startActivity(q); } catch (RuntimeException e) { asking = false; end(REFUSED, "no question: " + e); }
    }
    /** From here on nothing can be drawn that would be lost when Android closes the app. */
    static void putting() {
        state(PUTTING); uncover();
        cover = new AlertDialog.Builder(Main.now).setTitle("Putting in the update").setCancelable(false)
            .setMessage(Build.VERSION.SDK_INT < 34 ? "Drawslop closes for a moment and comes back with your drawing." : "Android closes Drawslop for this. Open it again and your drawing is there.").show();
        ui.postDelayed(late, LONGEST);
    }
    static void uncover() { ui.removeCallbacks(late); AlertDialog d = cover; cover = null; if (d != null) try { d.dismiss(); } catch (RuntimeException e) { Log.w("drawslop", e); } }
    static void end(int how, String said) {
        Log.i("drawslop", "update: ended, " + said); current = -1; question = null; asking = toSwitch = false; uncover();
        if (how != STOPPED && next != null) next.delete(); // stopped: it can still be put in, until the app is closed
        drop(app); state(how);
    }
    static void go() {
        putting(); File f = next;
        new Thread(() -> {
            try {
                current = -1; Main.settle(); drop(app);
                PackageInstaller i = app.getPackageManager().getPackageInstaller(); PackageInstaller.SessionParams q = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                q.setAppPackageName(app.getPackageName()); q.setSize(f.length()); q.setInstallReason(PackageManager.INSTALL_REASON_USER);
                if (Build.VERSION.SDK_INT >= 31) q.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
                int id = i.createSession(q);
                current = id;
                try (PackageInstaller.Session s = i.openSession(id)) {
                    try (InputStream in = new FileInputStream(f); OutputStream o = s.openWrite("Drawslop.apk", 0, f.length())) { byte[] b = new byte[1 << 16]; for (int n; (n = in.read(b)) > 0; ) o.write(b, 0, n); s.fsync(o); }
                    s.commit(answer(id));
                }
            } catch (IOException | RuntimeException e) { Log.w("drawslop", e); boolean full = full(e) || e instanceof IOException && room.getUsableSpace() < 2 * f.length(); ui.post(() -> end(full ? FULL : REFUSED, "" + e)); }
        }).start();
    }
    /** Where Android sends its answers. Before Android 14 it may open a screen with the last one, which then opens the new version; after that it only tells, and the person opens the app. */
    static IntentSender answer(int id) {
        int how = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0); // it writes its answer in there
        if (Build.VERSION.SDK_INT < 34) return PendingIntent.getActivity(app, id, new Intent(app, Back.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), how).getIntentSender();
        return PendingIntent.getBroadcast(app, id, new Intent(app, Answer.class), how).getIntentSender();
    }
    /** True: the new version is there. */
    static boolean heard(Context c, Intent i) {
        int s = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE); String said = i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE); Log.i("drawslop", "update: Android says " + s + ", " + said);
        if (s == PackageInstaller.STATUS_SUCCESS) { if (app == null) tidy(c.getApplicationContext()); return true; }
        if (app == null || i.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1) != current) return false; // who asked is gone
        if (s == PackageInstaller.STATUS_PENDING_USER_ACTION) { question = i.getParcelableExtra(Intent.EXTRA_INTENT); if (question == null) end(REFUSED, "an empty question"); else if (shown) ask(); }
        else end(s == PackageInstaller.STATUS_FAILURE_ABORTED ? STOPPED : s == PackageInstaller.STATUS_FAILURE_STORAGE ? FULL : REFUSED, said);
        return false;
    }
    public static class Answer extends BroadcastReceiver { @Override public void onReceive(Context c, Intent i) { heard(c, i); } }
    /** Nothing to see: it takes the answer and is gone. */
    public static class Back extends Activity {
        @Override protected void onCreate(Bundle b) {
            super.onCreate(b); if (heard(this, getIntent())) startActivity(new Intent(this, Main.class).setAction(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); finish();
        }
    }
}
