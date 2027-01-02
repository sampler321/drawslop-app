package app.drawslop;

import android.app.*;
import android.content.*;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.provider.*;
import android.text.InputType;
import android.util.*;
import android.view.*;
import android.view.inputmethod.*;
import android.widget.*;
import java.io.*;
import java.nio.ByteBuffer;
import java.security.MessageDigest;
import java.util.*;

/** The one screen of Drawslop. Everything seen is drawn by native code; this passes on pen, fingers and keys, and asks Android for files, pictures and letters. */
public class Main extends Activity implements SurfaceHolder.Callback {
    static { System.loadLibrary("drawslop"); }
    native void start(String dir, float scale, String script, boolean keep);
    native void window(Surface s, int w, int h, float scale);
    native void away(int how);
    native void ended(String list, String version, String crash);
    native void floor(float mb, float test);
    native void points(int kind, int dev, int id, int flags, float[] v, long[] t, int n);
    native void key(int kind, int k, int flags);
    native void answer(String path);
    native void hand(String path);
    /** From now on this is the screen that is asked for files and letters. */
    native void takeOver();
    /** Everything written so far reaches the disk. */
    static native void settle();

    /** started: a screen was made in this process. begun: native code runs. now: the newest screen. */
    static boolean started, begun;
    static Main now;
    static final String[] EXT = {"slop", "slop", "svg", "png", "svg", "png", "slopbrush", "slopbrush", "pdf", "jpg", "ai", "psd", "ttf", "ase"};
    Canvas_ view;
    File docs;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        // Native code runs once per process. When Android throws the screen away behind a picker or another app and makes a new one, that one takes over, as
        // a scene does on the iPad: the drawing stays as it is, and what was picked still arrives. Only after lost graphics everything starts afresh.
        Main was = now;
        if (started && (lost > 0 || !begun)) { finish(); startActivity(afresh()); android.os.Process.killProcess(android.os.Process.myPid()); return; }
        started = true; now = this;
        getWindow().setDecorFitsSystemWindows(false);
        getWindow().getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER; // no button under a camera
        view = new Canvas_(this);
        view.getHolder().addCallback(this);
        FrameLayout all = new FrameLayout(this); all.addView(view); all.setBackgroundColor(0xff1c1c1c); setContentView(all);
        // With another app beside it Android keeps its bars on the screen: the drawing and its buttons then lie between them.
        all.setOnApplyWindowInsetsListener((v, w) -> { Insets i = isInMultiWindowMode() ? w.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout()) : Insets.NONE; all.setPadding(i.left, i.top, i.right, i.bottom); return w; });
        // As on the iPad: it stays on while one looks at the drawing.
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        view.requestFocus();
        docs = new File(getFilesDir(), "Drawslop");
        docs.mkdirs();
        if (was == null) { files = new Files(getApplicationContext(), docs); watchAgain(); }
        else {
            files = was.files; takeOver(); view.next = was.view.next; // touches go on being counted: no number comes twice
            if (was.view.typing) key(13, 27, 0); // the keyboard went with the old screen
            // A question of our own went with it too, a picker did not: its answer comes to this screen.
            if (asking && (b == null || !picking)) reply(null);
        }
        // Not again when Android brings the app back: that file was taken in the first time.
        if (b == null && (getIntent().getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) == 0) opened(getIntent());
        if (was != null) return;
        Runnable go = () -> {
            begun = true;
            ended(Ends.list(this), Ends.version(this), getIntent().getStringExtra("script") == null ? null : getIntent().getStringExtra("crash"));
            lostBefore(getIntent().getIntExtra("lost", 0));
            floor(Ends.floor(this), getIntent().getFloatExtra("left", 0));
            Update.ready(this, docs, getIntent().getStringExtra("update"));
            start(docs.getPath(), scale(0, 0), getIntent().getStringExtra("script"), getIntent().getBooleanExtra("keep", false));
        };
        List<String> todo = files.packed();
        if (todo.isEmpty()) { go.run(); return; }
        // The app reads its brushes when it starts, so it starts once they are there.
        TextView t = new TextView(this); t.setText("Unpacking brushes…"); t.setTextColor(0xffdddddd); t.setBackgroundColor(0xff1c1c1c); t.setGravity(Gravity.CENTER); t.setTextSize(17); t.setClickable(true); all.addView(t);
        new Thread(() -> {
            boolean ok = files.unpack(todo, n -> runOnUiThread(() -> t.setText("Unpacking brushes… " + n + "%")));
            runOnUiThread(() -> { all.removeView(t); view.requestFocus(); go.run(); if (!ok) Toast.makeText(this, "Not all brushes could be unpacked. Is the tablet full? The rest follows at the next start.", Toast.LENGTH_LONG).show(); });
        }).start();
    }
    /** The same screen in a new process. After lost graphics it also says how often that was in a row; a test then goes on with its second script. */
    static int lost;
    Intent afresh() {
        Intent i = new Intent(this, Main.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK); if (lost == 0) return i;
        String after = getIntent().getStringExtra("after"); if (after != null) i.putExtra("script", after).putExtra("keep", true);
        return i.putExtra("lost", lost);
    }
    void again(int n) { lost = n; runOnUiThread(this::recreate); }
    native void lostBefore(int n);
    Files files;
    @Override public void onWindowFocusChanged(boolean on) {
        super.onWindowFocusChanged(on);
        if (!on) key(6, 0, 0); // every key is up: nobody tells when they are let go elsewhere
        WindowInsetsController c = getWindow().getInsetsController();
        if (on && c != null) { c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); c.hide(WindowInsets.Type.systemBars()); }
    }
    /** Whether work that only helps later had better wait: the tablet saves power, or its battery is under a fifth and it is not plugged in. */
    boolean saving() {
        PowerManager p = getSystemService(PowerManager.class); if (p != null && p.isPowerSaveMode()) return true;
        Intent b = registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED)); if (b == null) return false;
        int left = b.getIntExtra(BatteryManager.EXTRA_LEVEL, -1), of = b.getIntExtra(BatteryManager.EXTRA_SCALE, 100);
        return b.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) == 0 && left >= 0 && left * 5 < of;
    }
    // See native/android/leave.h.
    @Override protected void onStart() { super.onStart(); away(3); }
    @Override protected void onResume() { super.onResume(); away(1); Update.front(this, true); }
    @Override protected void onPause() { super.onPause(); Update.front(this, false); if (now == this) away(2); }
    @Override protected void onStop() { super.onStop(); if (now == this) away(4); }
    @Override public void onLowMemory() { super.onLowMemory(); away(5); }
    /** Higher levels are for apps that are off the screen: this one saved when it left. */
    @Override public void onTrimMemory(int level) { super.onTrimMemory(level); if (level >= TRIM_MEMORY_RUNNING_LOW && level < TRIM_MEMORY_UI_HIDDEN) away(5); }
    @Override public void onBackPressed() { if (view.typing) { typing(0); key(13, 27, 0); } else key(5, 1000 /* K_BACK in src/back.blood */, 0); }
    /** Back with nothing left to close: the app goes to the background, nothing ends. */
    void leave() { runOnUiThread(() -> moveTaskToBack(true)); }
    @Override public void surfaceCreated(SurfaceHolder h) {}
    @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int t) { fastest(h.getSurface()); window(h.getSurface(), w, t, scale(w, t)); }
    @Override public void surfaceDestroyed(SurfaceHolder h) { if (now == this) window(null, 0, 0, 0); }
    @Override public void onConfigurationChanged(android.content.res.Configuration c) { super.onConfigurationChanged(c); if (view != null) view.requestApplyInsets(); }
    /** Dots per point: as large to the eye as on the iPad, where a point is 1/132 of an inch. The panels need 600 points each way, as on Windows: in a window with less everything gets smaller, down to about half. */
    float scale(int w, int h) {
        DisplayMetrics m = new DisplayMetrics(); getWindowManager().getDefaultDisplay().getRealMetrics(m);
        float ppi = (float) Math.sqrt(m.xdpi * m.ydpi); // the same however it is turned
        if (!(ppi > 60 && ppi < 700)) ppi = m.densityDpi;
        float z = Math.round(ppi / 132f * 20) / 20f, least = (float) Math.floor(Math.min(w, h) / 600f * 20) / 20f; // in steps: new letters are made for each
        return Math.max(1f, least > 0 && least < z ? Math.max(least, z * .55f) : z);
    }
    /** Asks for all the pictures a second this screen can show, as on the iPad; Android may otherwise stay at 60. */
    void fastest(Surface s) {
        Display d = getWindowManager().getDefaultDisplay(); Display.Mode now = d.getMode(); float hz = now.getRefreshRate();
        for (Display.Mode m : d.getSupportedModes()) if (m.getPhysicalWidth() == now.getPhysicalWidth() && m.getPhysicalHeight() == now.getPhysicalHeight()) hz = Math.max(hz, m.getRefreshRate());
        if (s.isValid()) s.setFrameRate(hz, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
    }

    /** With its side button held, an S Pen on a Samsung tablet can send actions of its own, 211 to 214: down, up, move and cancel, in the order of the usual 0 to 3.
     *  They are made usual ones here, before any view sees them: a view gets nothing of a touch that does not begin with the usual down. */
    boolean side;
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        int a = e.getAction(); side = a >= 211 && a <= 214; if (side) e.setAction(a - 211);
        try { return super.dispatchTouchEvent(e); } finally { side = false; }
    }
    class Canvas_ extends SurfaceView {
        boolean typing, done, up; // up: the keyboard on the screen was seen
        int accent; // of a key that waits for its letter
        String mid = ""; // the word a keyboard is still working on, as far as the app has it
        final int[] ids = new int[96]; // 32 each for mouse, pen and fingers: a pen and a finger can both be number 0
        final boolean[] down = new boolean[96];
        int next;
        long touchAt;
        final float[] v = new float[5 * 256];
        final long[] t = new long[256];
        Canvas_(Context c) { super(c); setFocusable(true); setFocusableInTouchMode(true); setKeepScreenOn(false); setPointerIcon(PointerIcon.getSystemIcon(c, PointerIcon.TYPE_CROSSHAIR));
            // While a name or a search is typed the whole screen counts as a text field: Android would take every drag of the pen for handwriting and cancel it here.
            if (Build.VERSION.SDK_INT >= 33) setAutoHandwritingEnabled(false); }
        int mods(int meta) { return ((meta & (KeyEvent.META_CTRL_ON | KeyEvent.META_META_ON)) != 0 ? 8 : 0) | ((meta & KeyEvent.META_SHIFT_ON) != 0 ? 16 : 0) | ((meta & KeyEvent.META_ALT_ON) != 0 ? 32 : 0); }
        void put(MotionEvent e, int p, int at, int n) { // at: which earlier point, -1 for the newest
            boolean pen = e.getToolType(p) == MotionEvent.TOOL_TYPE_STYLUS || e.getToolType(p) == MotionEvent.TOOL_TYPE_ERASER;
            v[n * 5] = at < 0 ? e.getX(p) : e.getHistoricalX(p, at);
            v[n * 5 + 1] = at < 0 ? e.getY(p) : e.getHistoricalY(p, at);
            v[n * 5 + 2] = !pen ? .5f : Math.min(1, at < 0 ? e.getPressure(p) : e.getHistoricalPressure(p, at));
            float lean = pen ? at < 0 ? e.getAxisValue(MotionEvent.AXIS_TILT, p) : e.getHistoricalAxisValue(MotionEvent.AXIS_TILT, p, at) : 0, dir = at < 0 ? e.getOrientation(p) : e.getHistoricalOrientation(p, at);
            double r = Math.sin(lean), z = Math.cos(lean);
            v[n * 5 + 3] = (float) Math.toDegrees(Math.atan2(-Math.sin(dir) * r, z));
            v[n * 5 + 4] = (float) Math.toDegrees(Math.atan2(Math.cos(dir) * r, z));
            t[n] = at < 0 ? e.getEventTime() : e.getHistoricalEventTime(at);
        }
        /** One finger on a touchpad moves a pointer as a mouse does, though Android calls it a finger. Two that pinch are fingers. */
        boolean pad(MotionEvent e) { return e.isFromSource(InputDevice.SOURCE_MOUSE) && e.getPointerCount() == 1 && e.getClassification() != 5 /* a pinch */; }
        void send(MotionEvent e, int kind, int p) {
            int tool = e.getToolType(p), dev = tool == MotionEvent.TOOL_TYPE_STYLUS || tool == MotionEvent.TOOL_TYPE_ERASER ? 1 : tool == MotionEvent.TOOL_TYPE_MOUSE || pad(e) ? 0 : 2, i = dev * 32 + (e.getPointerId(p) & 31);
            // The first of its kind on the glass: one that is still counted from before was lifted without a word.
            if (kind == 1 && e.getActionMasked() == MotionEvent.ACTION_DOWN) { put(e, p, -1, 0); for (int k = dev * 32; k < dev * 32 + 32; k++) if (down[k]) { down[k] = false; points(11, dev, ids[k], 0, v, t, 1); } }
            if (kind == 11 && !down[i]) return; // Android takes back a touch it never told of: with pen and finger together it does that for the new one
            if (kind != 10) touchAt = e.getEventTime();
            if (kind == 1 || ids[i] == 0) ids[i] = ++next;
            int f = mods(e.getMetaState()) | (tool == MotionEvent.TOOL_TYPE_ERASER ? 1 : 0) | ((e.getButtonState() & (MotionEvent.BUTTON_STYLUS_PRIMARY | MotionEvent.BUTTON_SECONDARY)) != 0 || side ? 2 : 0) | ((e.getButtonState() & MotionEvent.BUTTON_STYLUS_SECONDARY) != 0 ? 2 | 512 /* the second of two */ : 0) | ((e.getButtonState() & MotionEvent.BUTTON_TERTIARY) != 0 ? 4 : 0);
            // Android takes fingers back as soon as a pen comes near, before it is down: 128 tells the app, which then still puts back what the hand moved.
            if (kind == 11 && dev == 2) f |= 128;
            int n = 0, h = kind == 2 || kind == 10 ? Math.min(255, e.getHistorySize()) : 0;
            for (int k = 0; k < h; k++) put(e, p, k, n++);
            put(e, p, -1, n++);
            points(kind, dev, ids[i], f, v, t, n);
            if (kind == 3 || kind == 11) ids[i] = 0;
            if (kind != 2 && kind != 10) down[i] = kind == 1;
        }
        /** Whether anything touches the glass. Silent for a second does not count: Android can forget to tell that a finger was lifted. */
        boolean touched(long now) { if (now - touchAt < 1000) for (boolean b : down) if (b) return true; return false; }
        /** As on the iPad the sides are for drawing: Android would show its bars for a line that begins there, and take the next one for its back gesture. Not while typing: that gesture puts the keyboard away. */
        void sides() { setSystemGestureExclusionRects(typing ? Collections.emptyList() : Collections.singletonList(new Rect(0, 0, getWidth(), getHeight()))); }
        @Override protected void onLayout(boolean c, int l, int t, int r, int b) { super.onLayout(c, l, t, r, b); sides(); }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int a = e.getActionMasked(), p = e.getActionIndex();
            // Two fingers that slide over a touchpad come as one finger on the screen (Android 14): they are its wheel.
            if (e.getClassification() == 3 /* CLASSIFICATION_TWO_FINGER_SWIPE */ && e.getPointerCount() == 1) {
                if (a == MotionEvent.ACTION_MOVE) wheel(e, (e.getY() - slid) / (64 * getResources().getDisplayMetrics().density));
                slid = e.getY(); return true;
            }
            if (a == MotionEvent.ACTION_DOWN) requestUnbufferedDispatch(e);
            // The caret may move: what was typed so far stands.
            if (a == MotionEvent.ACTION_DOWN) stands();
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) send(e, 1, p);
            else if (a == MotionEvent.ACTION_MOVE) for (int i = 0; i < e.getPointerCount(); i++) send(e, 2, i);
            // A palm that Android took for a finger is taken back.
            else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP) send(e, (e.getFlags() & MotionEvent.FLAG_CANCELED) != 0 ? 11 : 3, p);
            else if (a == MotionEvent.ACTION_CANCEL) for (int i = 0; i < e.getPointerCount(); i++) send(e, 11, i);
            return true;
        }
        @Override public boolean onHoverEvent(MotionEvent e) { if (e.getActionMasked() == MotionEvent.ACTION_HOVER_EXIT) points(14, 0, 1, 0, v, t, 1); else if (!touched(e.getEventTime())) send(e, 10, 0); /* else the touches tell where it is */ return true; }
        @Override public boolean onGenericMotionEvent(MotionEvent e) {
            if (e.getActionMasked() != MotionEvent.ACTION_SCROLL) return super.onGenericMotionEvent(e);
            wheel(e, e.getAxisValue(MotionEvent.AXIS_VSCROLL)); return true;
        }
        float slid;
        void wheel(MotionEvent e, float by) { v[0] = e.getX(); v[1] = e.getY(); v[2] = by; v[3] = v[4] = 0; t[0] = e.getEventTime(); points(4, 0, 1, mods(e.getMetaState()), v, t, 1); }
        int vk(int c) {
            if (c >= KeyEvent.KEYCODE_A && c <= KeyEvent.KEYCODE_Z) return 65 + c - KeyEvent.KEYCODE_A;
            if (c >= KeyEvent.KEYCODE_0 && c <= KeyEvent.KEYCODE_9) return 48 + c - KeyEvent.KEYCODE_0;
            if (c >= KeyEvent.KEYCODE_F1 && c <= KeyEvent.KEYCODE_F12) return 112 + c - KeyEvent.KEYCODE_F1;
            if (c >= KeyEvent.KEYCODE_NUMPAD_0 && c <= KeyEvent.KEYCODE_NUMPAD_9) return 96 + c - KeyEvent.KEYCODE_NUMPAD_0;
            switch (c) {
                case KeyEvent.KEYCODE_PAGE_UP: return 33; case KeyEvent.KEYCODE_PAGE_DOWN: return 34; case KeyEvent.KEYCODE_MOVE_END: return 35; case KeyEvent.KEYCODE_MOVE_HOME: return 36; case KeyEvent.KEYCODE_NUMPAD_ADD: return 107; case KeyEvent.KEYCODE_NUMPAD_SUBTRACT: return 109; case KeyEvent.KEYCODE_PLUS: return 187;
                case KeyEvent.KEYCODE_SEMICOLON: return 186; case KeyEvent.KEYCODE_SLASH: return 191; case KeyEvent.KEYCODE_GRAVE: return 192; case KeyEvent.KEYCODE_BACKSLASH: return 220; case KeyEvent.KEYCODE_APOSTROPHE: return 222;
                case KeyEvent.KEYCODE_FORWARD: return 6; // the front button of a mouse at the thumb; the other one is Android's own way back
                case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_NUMPAD_ENTER: return 13; case KeyEvent.KEYCODE_ESCAPE: return 27; case KeyEvent.KEYCODE_DEL: return 8; case KeyEvent.KEYCODE_FORWARD_DEL: return 46;
                case KeyEvent.KEYCODE_TAB: return 9; case KeyEvent.KEYCODE_SPACE: return 32; case KeyEvent.KEYCODE_DPAD_LEFT: return 37; case KeyEvent.KEYCODE_DPAD_UP: return 38; case KeyEvent.KEYCODE_DPAD_RIGHT: return 39; case KeyEvent.KEYCODE_DPAD_DOWN: return 40;
                case KeyEvent.KEYCODE_LEFT_BRACKET: return 219; case KeyEvent.KEYCODE_RIGHT_BRACKET: return 221; case KeyEvent.KEYCODE_EQUALS: return 187; case KeyEvent.KEYCODE_MINUS: return 189; case KeyEvent.KEYCODE_COMMA: return 188; case KeyEvent.KEYCODE_PERIOD: return 190;
                case KeyEvent.KEYCODE_SHIFT_LEFT: case KeyEvent.KEYCODE_SHIFT_RIGHT: return 16; case KeyEvent.KEYCODE_CTRL_LEFT: case KeyEvent.KEYCODE_CTRL_RIGHT: case KeyEvent.KEYCODE_META_LEFT: case KeyEvent.KEYCODE_META_RIGHT: return 17; case KeyEvent.KEYCODE_ALT_LEFT: case KeyEvent.KEYCODE_ALT_RIGHT: return 18;
            }
            return 0;
        }
        /** An accent with no letter to sit on, as the sign on its key: ' then a space writes '. */
        int alone(int u) { switch (u) { case 0xb4: return '\''; case 0xa8: return '"'; case 0x2cb: return '`'; case 0x2c6: return '^'; case 0x2dc: return '~'; } return u; }
        /** A letter from a real keyboard. An accent of its own (^ on a French one, ' on an international one) waits for the letter it belongs to. */
        void letter(KeyEvent e) {
            int u = e.getUnicodeChar();
            if ((u & KeyCharacterMap.COMBINING_ACCENT) != 0) { accent = u & KeyCharacterMap.COMBINING_ACCENT_MASK; return; }
            if (u < 32) return;
            if (accent != 0) { int d = KeyCharacterMap.getDeadChar(accent, u); if (d != 0) u = d; else Main.this.key(13, alone(accent), 0); if (d == accent) u = alone(u); accent = 0; }
            Main.this.key(13, u, 0);
        }
        @Override public boolean onKeyDown(int c, KeyEvent e) {
            // The numbers at the side write numbers, also with Num Lock off: nothing shows on a tablet that it is off.
            if (typing && (mods(e.getMetaState()) & 8) == 0 && (c >= KeyEvent.KEYCODE_NUMPAD_0 && c <= KeyEvent.KEYCODE_NUMPAD_9 || c == KeyEvent.KEYCODE_NUMPAD_DOT)) { stands(); accent = 0; Main.this.key(13, c == KeyEvent.KEYCODE_NUMPAD_DOT ? '.' : 48 + c - KeyEvent.KEYCODE_NUMPAD_0, 0); return true; }
            int k = vk(c); boolean sign = typing && (mods(e.getMetaState()) & 8) == 0 && e.getUnicodeChar() != 0;
            // What is no shortcut here may still write.
            if (k == 0) { if (!sign) return super.onKeyDown(c, e); stands(); letter(e); return true; }
            Main.this.key(5, k, mods(e.getMetaState()) | (e.getRepeatCount() > 0 ? 64 : 0));
            if (!typing || k >= 16 && k <= 18) return true;
            if (k != 8) stands(); else if (accent == 0) mid = Typed.less(mid, 1);
            if (k == 8 && accent != 0) accent = 0; else if (k == 8 || k == 13) { accent = 0; Main.this.key(13, k, 0); } else if (sign) letter(e);
            return true;
        }
        @Override public boolean onKeyUp(int c, KeyEvent e) { int k = vk(c); if (k == 0) return super.onKeyUp(c, e); Main.this.key(6, k, mods(e.getMetaState())); return true; }
        @Override public boolean onKeyPreIme(int c, KeyEvent e) { if (c == KeyEvent.KEYCODE_BACK && typing) { if (e.getAction() == KeyEvent.ACTION_UP) { typing(0); Main.this.key(13, 27, 0); } return true; } return super.onKeyPreIme(c, e); }
        /** The keyboard starts on a new word; what it wrote stays. */
        void stands() { if (!mid.isEmpty()) { mid = ""; getSystemService(InputMethodManager.class).restartInput(this); } }
        /** Puts this in the place of the word being typed, see Typed.java. */
        void write(CharSequence s) {
            String to = Typed.clean(s); Typed.change(mid, to, c -> Main.this.key(13, c, 0));
            mid = to;
        }
        // Keyboards have a key of their own to put them away, which is not the back key. A look a little later: from one field to the next it goes and comes back.
        @Override public WindowInsets onApplyWindowInsets(WindowInsets w) {
            if (w.isVisible(WindowInsets.Type.ime())) up = true; else if (!typing) up = false; else if (up) postDelayed(this::gone, 500);
            return super.onApplyWindowInsets(w);
        }
        void gone() {
            WindowInsets w = getRootWindowInsets(); if (!typing || !up || w == null || w.isVisible(WindowInsets.Type.ime())) return;
            up = false; typing(0); Main.this.key(13, 27, 0);
        }
        @Override public boolean onCheckIsTextEditor() { return typing; }
        @Override public InputConnection onCreateInputConnection(EditorInfo o) {
            if (!typing) return null;
            o.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            o.imeOptions = (done ? EditorInfo.IME_ACTION_DONE : EditorInfo.IME_ACTION_SEARCH) | EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN;
            return new BaseInputConnection(this, false) {
                // Some keyboards send a word again with every letter, and once more when it is done: only what is different goes to the app.
                @Override public boolean commitText(CharSequence s, int p) { write(s); mid = ""; return true; }
                @Override public boolean setComposingText(CharSequence s, int p) { write(s); return true; }
                @Override public boolean finishComposingText() { mid = ""; return super.finishComposingText(); }
                @Override public boolean deleteSurroundingText(int a, int b) { for (int i = 0; i < a; i++) Main.this.key(13, 8, 0); mid = Typed.less(mid, a); return true; }
                @Override public boolean deleteSurroundingTextInCodePoints(int a, int b) { return deleteSurroundingText(a, b); }
                @Override public boolean performEditorAction(int a) { stands(); Main.this.key(13, 13, 0); return true; }
            };
        }
    }

    // ---- called by native code, on its own thread
    void typing(int on) {
        runOnUiThread(() -> { InputMethodManager m = getSystemService(InputMethodManager.class); view.typing = on != 0; view.done = on == 2; view.mid = ""; view.accent = 0; view.sides();
            if (on != 0) { view.requestFocus(); m.restartInput(view); m.showSoftInput(view, 0); } else m.hideSoftInputFromWindow(view.getWindowToken(), 0); });
    }
    void page(String url) { runOnUiThread(() -> { try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); } catch (Exception e) { say("No browser to show " + url); } }); }
    void say(String what) { runOnUiThread(() -> Toast.makeText(this, what, Toast.LENGTH_LONG).show()); }
    /** The words of the iPad. The empty view goes, or it would lie over them as a black hole. On the newest screen: another may have taken over meanwhile. */
    void noGraphics() {
        runOnUiThread(() -> { begun = false; /* closed and opened again it must try afresh, also when Android kept the process: see onCreate */ TextView t = new TextView(now); t.setText("Drawslop could not start its graphics.\n\nClose the app and open it again. If that does not help, restart the tablet.\nYour drawings are safe."); t.setTextColor(0xffffffff); t.setBackgroundColor(0xff1c1c1c); t.setGravity(Gravity.CENTER); t.setTextSize(20); now.setContentView(t); });
    }
    /** Whether native code waits for the name of a file. Not after Android ended the app behind a picker: then nobody does. */
    static volatile boolean asking, picking; // picking: in a screen of Android's, which outlives ours
    void reply(String path) { if (!asking) return; asking = picking = false; answer(path); }
    void ask(int kind, String name) { asking = true; runOnUiThread(() -> { if (!asking) return; if (now.isDestroyed()) reply(null); else now.asked(kind, name); }); }
    void asked(int kind, String name) { if (kind == 0 || kind == 2 || kind == 3 || kind == 6 || kind >= 8 && kind < 12) save(EXT[kind], name.isEmpty() ? "Untitled" : name); else open(kind); }
    void save(String ext, String was) {
        EditText f = new EditText(this); f.setText(was); f.setSingleLine(); f.setSelectAllOnFocus(true);
        FrameLayout box = new FrameLayout(this); int q = (int) (20 * getResources().getDisplayMetrics().density); box.setPadding(q, q / 2, q, 0); box.addView(f);
        AlertDialog w = new AlertDialog.Builder(this).setTitle("Save as").setView(box).setOnCancelListener(d -> reply(null)).setNegativeButton("Cancel", (d, i) -> reply(null)).setPositiveButton("Save", (d, i) -> {
            String s = f.getText().toString().replace('/', '-').trim(); while (s.startsWith(".")) s = s.substring(1); if (s.isEmpty()) s = "Untitled";
            if (ext.equals("slop") && (s.equals("autosave") || s.equals("autosave.slop"))) s = "autosave 1"; // that file is the app's own: the next drawing would be written over this one
            String n = s; File p = new File(docs, s.endsWith("." + ext) ? s : s + "." + ext);
            if (!p.exists() && copy(p.getName(), Environment.DIRECTORY_DOWNLOADS + "/Drawslop/") == null) { chose(p); return; }
            new AlertDialog.Builder(this).setTitle("Replace “" + p.getName() + "”?").setOnCancelListener(e -> save(ext, n)).setNegativeButton("Rename", (e, j) -> save(ext, n)).setPositiveButton("Replace", (e, j) -> chose(p)).show();
        }).create();
        // The keyboard comes with it, as on the iPad.
        w.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE); w.show(); f.requestFocus();
    }
    /** Drawings and brushes: those in the app's own folder first, and a way to all other files. */
    void open(int kind) {
        if (kind == 14) { // a folder for backups, see Vault
            picking = true; try { startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION), 1 + kind); } catch (ActivityNotFoundException e) { reply(null); }
            return;
        }
        if (kind == 5) { // as on the iPad: the photos, or any file
            new AlertDialog.Builder(this).setTitle("Choose a picture").setItems(new String[]{"Photos", "Files"}, (d, i) -> { if (i == 0) pick(kind, PHOTOS); else pick(kind); }).setOnCancelListener(d -> reply(null)).setNegativeButton("Cancel", (d, i) -> reply(null)).show();
            return;
        }
        File[] mine = kind == 1 || kind == 7 ? docs.listFiles(f -> f.getName().endsWith("." + EXT[kind]) && !f.getName().equals("autosave.slop")) : null; // that one is the app's own, and saving to it would damage it
        if (mine == null || mine.length == 0) { pick(kind); return; }
        Arrays.sort(mine, (a, b) -> Long.compare(b.lastModified(), a.lastModified()));
        String[] names = new String[mine.length]; for (int i = 0; i < names.length; i++) names[i] = mine[i].getName();
        new AlertDialog.Builder(this).setTitle("Open").setItems(names, (d, i) -> reply(mine[i].getPath())).setOnCancelListener(d -> reply(null)).setNegativeButton("Cancel", (d, i) -> reply(null)).setNeutralButton("Other files…", (d, i) -> pick(kind)).show();
    }
    /** Android's own photo picker (MediaStore.ACTION_PICK_IMAGES), which also has the photos that are only in the cloud; on older tablets the gallery app. */
    static final Intent[] PHOTOS = {new Intent("android.provider.action.PICK_IMAGES").setType("image/*"), new Intent(Intent.ACTION_PICK).setDataAndType(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, "image/*")};
    /** Any file, or what `first` opens where the tablet has that. */
    void pick(int kind, Intent... first) {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType(kind == 5 ? "image/*" : "*/*");
        if (kind == 4) i.putExtra(Intent.EXTRA_MIME_TYPES, new String[]{"image/svg+xml", "image/svg", "text/xml", "application/xml"});
        picking = true;
        for (Intent f : first) try { startActivityForResult(f, 1 + kind); return; } catch (ActivityNotFoundException e) { Log.w("drawslop", "no " + f.getAction()); }
        try { startActivityForResult(i, 1 + kind); } catch (ActivityNotFoundException e) { reply(null); }
    }
    @Override protected void onActivityResult(int req, int res, Intent d) {
        Uri u = res == RESULT_OK && d != null ? d.getData() : null; boolean waits = asking;
        if (!waits) { if (u != null) late(req - 1, u); return; }
        new Thread(() -> {
            String p = u == null ? null : req == 15 ? Vault.take(getApplicationContext(), u) : req == 2 ? files.reach(u) : files.fetch(u);
            if (u != null && p == null) now.say(req == 15 ? "Drawslop may not write in that folder. Choose another one" : "Could not read that file"); // or nothing would happen, as if it was not tapped
            reply(p);
        }).start();
    }
    /** Android ended the app behind the picker. What can only be meant in one way is still done; a picture could be for the page or for a brush, so that is asked again. */
    void late(int kind, Uri u) {
        new Thread(() -> {
            String n = files.name(u).toLowerCase(Locale.ROOT);
            boolean sure = kind == 1 || kind == 4 && n.endsWith(".svg") || kind == 7 && (n.endsWith(".slopbrush") || n.endsWith(".brush") || n.endsWith(".brushset") || n.endsWith(".brushlibrary") || n.endsWith(".abr") || n.endsWith(".ai"));
            String p = !sure ? null : kind == 1 ? files.reach(u) : files.fetch(u); if (p != null) { hand(p); return; } // a drawing is saved back to where it was picked
            runOnUiThread(() -> Toast.makeText(this, sure ? "Could not read that file" : "Android closed Drawslop while you were choosing. Your drawing is still here; please choose again.", Toast.LENGTH_LONG).show());
        }).start();
    }
    /** Called by native code: writes a drawing back to where it was picked, see Files. */
    int put(String path, ByteBuffer data) { return files.put(path, data); }
    /** Called by native code, on a thread of its own: the folder for backups, see Vault. */
    static int backup(int what, byte[] from, byte[] to) { return Vault.work(now.getApplicationContext(), what, new String(from, java.nio.charset.StandardCharsets.UTF_8), new String(to, java.nio.charset.StandardCharsets.UTF_8)); }
    static void copy(InputStream i, File f) throws IOException { try (OutputStream o = new FileOutputStream(f)) { byte[] b = new byte[1 << 16]; for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n); } }
    @Override protected void onNewIntent(Intent i) { super.onNewIntent(i); opened(i); }
    void opened(Intent i) {
        Uri u = Intent.ACTION_VIEW.equals(i.getAction()) ? i.getData() : Intent.ACTION_SEND.equals(i.getAction()) ? (Uri) i.getParcelableExtra(Intent.EXTRA_STREAM) : null;
        if (u != null) new Thread(() -> { String p = files.fetch(u); if (p != null) hand(p); else runOnUiThread(() -> Toast.makeText(this, "Could not read that file", Toast.LENGTH_LONG).show()); }).start();
    }
    /** What is to be shared goes to Download/Drawslop/Shared, and the share menu opens for it. */
    void share(String path) {
        if (path.contains("\n")) { shareAll(path.split("\n")); return; }
        File f = new File(path);
        try {
            Uri u = publish(f);
            // The clip lets the menu itself look at the file: without it a picture has no preview there, and the name is a number.
            Intent send = new Intent(Intent.ACTION_SEND).setType(type(path)).putExtra(Intent.EXTRA_STREAM, u).putExtra(Intent.EXTRA_TITLE, f.getName()).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            send.setClipData(android.content.ClipData.newUri(getContentResolver(), f.getName(), u));
            runOnUiThread(() -> startActivity(Intent.createChooser(send, null)));
        } catch (Exception e) { failed(f.getName() + " could not be shared. Is the tablet full?", e); }
    }
    /** The same for several at once. What could not be put there is left out, and said. */
    void shareAll(String[] paths) {
        java.util.ArrayList<Uri> all = new java.util.ArrayList<>(); android.content.ClipData clip = null; String kind = null; int lost = 0;
        for (String p : paths) {
            if (p.isEmpty()) continue;
            File f = new File(p);
            try {
                Uri u = publish(f); all.add(u);
                if (clip == null) clip = android.content.ClipData.newUri(getContentResolver(), f.getName(), u); else clip.addItem(new android.content.ClipData.Item(u));
                kind = kind == null || kind.equals(type(p)) ? type(p) : "*/*";
            } catch (Exception e) { lost++; Log.w("drawslop", e); }
        }
        if (lost > 0) failed(lost + " of " + paths.length + " could not be shared. Is the tablet full?", null);
        if (all.isEmpty()) return;
        Intent send = new Intent(Intent.ACTION_SEND_MULTIPLE).setType(kind).putParcelableArrayListExtra(Intent.EXTRA_STREAM, all).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        send.setClipData(clip);
        runOnUiThread(() -> startActivity(Intent.createChooser(send, null)));
    }
    /** The clipboard. Android has no number for what is on it, but says when it was put there. Runs on the native thread. */
    static long clipMine = -1;
    static long clipAt(ClipboardManager m) { android.content.ClipDescription d = m.getPrimaryClipDescription(); return d == null ? 0 : d.getTimestamp(); }
    static boolean isSvg(String s) { String t = s.substring(0, Math.min(s.length(), 4000)).trim(); return t.startsWith("<") && t.contains("<svg"); }
    String clip(int how, String path) {
        try {
            ClipboardManager m = getSystemService(ClipboardManager.class);
            if (how == 0) { clipMine = clipAt(m); return null; }
            if (how == 2) {
                File d = new File(docs, "Shared"); d.mkdirs(); File f = new File(d, "copied.png"); try (InputStream i = new FileInputStream(path)) { copy(i, f); }
                Uri u = publish(f); f.delete(); m.setPrimaryClip(android.content.ClipData.newUri(getContentResolver(), "Drawslop", u)); clipMine = clipAt(m); return "yes";
            }
            if (!m.hasPrimaryClip() || clipAt(m) == clipMine) return null;
            android.content.ClipData c = m.getPrimaryClip(); if (c == null || c.getItemCount() == 0) return null;
            android.content.ClipData.Item i = c.getItemAt(0); CharSequence s = i.getText();
            if (s != null && isSvg(s.toString())) { File f = new File(path, "pasted.svg"); try (OutputStream o = new FileOutputStream(f)) { o.write(s.toString().getBytes("UTF-8")); } return f.getPath(); }
            Uri u = i.getUri(); if (u == null || !"content".equals(u.getScheme())) return null;
            String k = getContentResolver().getType(u); if (k == null || !k.startsWith("image/")) return null;
            File f = new File(path, k.startsWith("image/svg") ? "pasted.svg" : k.equals("image/png") ? "pasted.png" : "pasted.jpg");
            try (InputStream n = getContentResolver().openInputStream(u)) { copy(n, f); } return f.getPath();
        } catch (Exception e) { Log.w("drawslop", e); return null; }
    }
    void failed(String s, Exception e) { Log.w("drawslop", e); runOnUiThread(() -> Toast.makeText(this, s, Toast.LENGTH_LONG).show()); }
    /** Puts a copy where other apps and the Files app find it: Download, Drawslop. The same name replaces the copy made before, unless that was renamed,
        moved or thrown away since. What is only shared has a folder of its own, so it never replaces something that was saved. */
    synchronized Uri publish(File f) throws IOException {
        // Remembered are where it is, the name it got there and what was written, or nothing for that while it is being written.
        boolean shared = "Shared".equals(f.getParentFile().getName()); String key = (shared ? "Shared/" : "") + f.getName(), place = Environment.DIRECTORY_DOWNLOADS + "/Drawslop/" + (shared ? "Shared/" : "");
        ContentResolver r = getContentResolver(); SharedPreferences had = getSharedPreferences("copies", 0); String[] was = had.getString(key, "").split("\n", -1);
        // Exported before, and only in Download now: that one is what is meant.
        if (!f.exists()) { Uri u = copy(key, place); if (u != null) return u; }
        if (!f.canRead()) throw new FileNotFoundException(f.getPath());
        if (!was[0].isEmpty() && there(Uri.parse(was[0]), was.length > 1 ? was[1] : f.getName(), place)) {
            if (docs.getUsableSpace() < f.length()) throw new IOException("no room"); // the copy that is there stays whole
            Uri u = Uri.parse(was[0]);
            // A drawing that somebody else wrote there since stays, and this one gets a copy beside it.
            if (!key.endsWith(".slop") || was.length < 3 || was[2].isEmpty() || was[2].equals(mark(u))) {
                String at = u + "\n" + (was.length > 1 ? was[1] : f.getName()) + "\n"; had.edit().putString(key, at).commit();
                try { String m = fill(u, f); had.edit().putString(key, at + m).commit(); return u; } catch (IOException | RuntimeException e) { Log.w("drawslop", e); drop(u); }
            }
        }
        // Other apps see it once it is whole.
        String type = android.webkit.MimeTypeMap.getSingleton().getMimeTypeFromExtension(f.getName().substring(f.getName().lastIndexOf('.') + 1)); // Android's own idea of it, or a second one is called "a.ai (1)"
        ContentValues v = new ContentValues(); v.put(MediaStore.MediaColumns.DISPLAY_NAME, f.getName()); v.put(MediaStore.MediaColumns.MIME_TYPE, type == null ? "application/octet-stream" : type); v.put(MediaStore.MediaColumns.RELATIVE_PATH, place); v.put(MediaStore.MediaColumns.IS_PENDING, 1);
        Uri u = r.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v); if (u == null) throw new IOException("no place in Download");
        String m; try { m = fill(u, f); v.clear(); v.put(MediaStore.MediaColumns.IS_PENDING, 0); r.update(u, v, null, null); } catch (IOException | RuntimeException e) { drop(u); throw e; }
        had.edit().putString(key, u + "\n" + files.name(u) + "\n" + m).commit(); return u;
    }
    /** The copy in Download that was made before, null when it is not there under its name any more. */
    Uri copy(String key, String place) {
        String[] was = getSharedPreferences("copies", 0).getString(key, "").split("\n", -1); if (was[0].isEmpty()) return null;
        Uri u = Uri.parse(was[0]); return there(u, was.length > 1 ? was[1] : key.substring(key.lastIndexOf('/') + 1), place) ? u : null;
    }
    /** A finished picture or page is only needed once: when the copy in Download is whole, the one in the app's own folder goes. Drawings stay, those are worked on. */
    synchronized void once(String n) {
        String[] was = getSharedPreferences("copies", 0).getString(n, "").split("\n", -1); File f = new File(docs, n);
        if (!n.matches(".*\\.(png|jpg|pdf|svg|ai)") || was.length < 3 || was[2].isEmpty() || !f.exists() || copy(n, Environment.DIRECTORY_DOWNLOADS + "/Drawslop/") == null || !was[2].equals(mark(Uri.parse(was[0])))) return;
        try (InputStream i = new FileInputStream(f)) { if (!was[2].equals(hex(sum(i)))) return; } catch (IOException e) { Log.w("drawslop", e); return; }
        if (f.delete()) Log.i("drawslop", n + " is in Download only now");
    }
    boolean there(Uri u, String name, String place) {
        try (android.database.Cursor q = getContentResolver().query(u, new String[]{MediaStore.MediaColumns.DISPLAY_NAME, MediaStore.MediaColumns.RELATIVE_PATH, MediaStore.MediaColumns.IS_TRASHED}, null, null, null)) {
            return q != null && q.moveToFirst() && name.equals(q.getString(0)) && place.equalsIgnoreCase(q.getString(1)) && q.getInt(2) == 0;
        } catch (RuntimeException e) { Log.w("drawslop", e); return false; }
    }
    /** Copies it there and tells its mark, the same as mark() makes of the file afterwards. */
    String fill(Uri u, File f) throws IOException {
        MessageDigest d = digest();
        try (InputStream i = new FileInputStream(f); OutputStream o = getContentResolver().openOutputStream(u, "wt")) { if (o == null) throw new IOException("not to be opened"); byte[] b = new byte[1 << 16]; for (int n; (n = i.read(b)) > 0; ) { o.write(b, 0, n); d.update(b, 0, n); } }
        return hex(d);
    }
    /** What is there now, null when it can not be read. */
    String mark(Uri u) {
        try (InputStream i = getContentResolver().openInputStream(u)) { return hex(sum(i)); } catch (IOException | RuntimeException e) { Log.w("drawslop", e); return null; }
    }
    static MessageDigest sum(InputStream i) throws IOException { MessageDigest d = digest(); byte[] b = new byte[1 << 16]; for (int n; (n = i.read(b)) > 0; ) d.update(b, 0, n); return d; }
    static MessageDigest digest() { try { return MessageDigest.getInstance("SHA-256"); } catch (java.security.NoSuchAlgorithmException e) { throw new IllegalStateException(e); } }
    static String hex(MessageDigest d) { StringBuilder h = new StringBuilder(); for (byte b : d.digest()) h.append(String.format("%02x", b)); return h.toString(); }
    void drop(Uri u) { try { getContentResolver().delete(u, null, null); } catch (RuntimeException e) { Log.w("drawslop", e); } }
    static String type(String path) { return path.endsWith(".png") ? "image/png" : path.endsWith(".jpg") ? "image/jpeg" : path.endsWith(".pdf") ? "application/pdf" : path.endsWith(".svg") ? "image/svg+xml" : path.endsWith(".txt") ? "text/plain" : "application/octet-stream"; }
    /** Files saved under a name of the user's choice are copied out as soon as they are complete. */
    static final Set<String> chosen = Collections.synchronizedSet(new HashSet<>());
    static FileObserver watch;
    void chose(File p) { chosen.add(p.getName()); watch(); reply(p.getPath()); }
    void watch() {
        if (watch != null) return;
        // Every file is written under another name first and gets its own when it is whole: only that counts.
        watch = new FileObserver(docs, FileObserver.MOVED_TO) { @Override public void onEvent(int e, String n) { if (n != null && chosen.contains(n)) try { String s = files.name(publish(new File(docs, n))); once(n); boolean also = new File(docs, n).exists(); runOnUiThread(() -> Toast.makeText(Main.this, (also ? "Also in" : "In") + " Download, Drawslop: " + s, Toast.LENGTH_LONG).show()); } catch (Exception x) { failed(n + " could not be put in Download. Is the tablet full?", x); } } };
        watch.startWatching();
    }
    /** Drawings that have a copy in Download keep it up to date after a restart too. A copy that was being written when the app was closed may be half: that one is made again. */
    void watchAgain() {
        List<File> half = new ArrayList<>(); List<String> done = new ArrayList<>();
        getSharedPreferences("copies", 0).getAll().forEach((n, was) -> { File f = new File(docs, n); if (n.contains("/") || n.equals("autosave.slop") || !f.exists()) return; if (n.endsWith(".slop")) { chosen.add(n); watch(); } if (was.toString().endsWith("\n")) half.add(f); else if (!n.endsWith(".slop")) done.add(n); });
        if (half.size() + done.size() > 0) new Thread(() -> { for (File f : half) try { publish(f); } catch (Exception e) { Log.w("drawslop", e); } for (String n : done) once(n); }).start();
    }
    static byte[] decode(String path, int most, int how, int[] size) throws IOException {
        Bitmap b = ImageDecoder.decodeBitmap(ImageDecoder.createSource(new File(path)), (d, info, s) -> {
            int w = info.getSize().getWidth(), h = info.getSize().getHeight(); float k = how == 3 ? (float) most / Math.min(w, h) : (float) most / Math.max(w, h); if (how == 0) k = Math.min(1, k);
            d.setOnPartialImageListener(e -> true); // a photo that was cut short shows what there is of it, as on the iPad
            d.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE); d.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB));
            if (how == 1) d.setTargetSize(most, most); else {
                int tw = Math.max(1, Math.round(w * k)), th = Math.max(1, Math.round(h * k)); d.setTargetSize(tw, th);
                // Of a very narrow picture only the middle, all that is looked at: the whole of it would not fit in memory.
                if (how == 3 && Math.max(tw, th) > 8 * most) { int cw = Math.min(tw, most), ch = Math.min(th, most), x = (tw - cw) / 2, y = (th - ch) / 2; d.setCrop(new Rect(x, y, x + cw, y + ch)); }
            }
        });
        if (b.getConfig() != Bitmap.Config.ARGB_8888) b = b.copy(Bitmap.Config.ARGB_8888, false);
        size[0] = b.getWidth(); size[1] = b.getHeight(); byte[] o = new byte[size[0] * size[1] * 4]; b.copyPixelsToBuffer(ByteBuffer.wrap(o)); return o;
    }
    static boolean encode(String path, ByteBuffer px, int w, int h, float dpi, float quality) throws IOException {
        return pack(path, bitmap(px, w, h), dpi, quality, new Packing());
    }
    static Bitmap bitmap(ByteBuffer px, int w, int h) { Bitmap b = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888); b.copyPixelsFromBuffer(px); return b; }
    /** A picture on its way to a file. how: 101 under way, 1 the file is there, 0 it failed. */
    static class Packing { volatile boolean no; volatile int how = 101; Thread by; }
    static Packing packing; // only of the app's own thread
    /** The same on a thread of its own: a large picture takes many seconds, and meanwhile the app goes on listening and Cancel works. */
    static boolean encodeSoon(String path, ByteBuffer px, int w, int h, float dpi, float quality) {
        Bitmap b = bitmap(px, w, h); Packing q = new Packing();
        q.by = new Thread(() -> { boolean ok = false; try { ok = pack(path, b, dpi, quality, q); } catch (Throwable e) { Log.w("drawslop", e); } q.how = ok ? 1 : 0; });
        q.by.start(); packing = q; return true;
    }
    /** How it stands, -1: nothing is being written. With stop it ends, and what was there under that name stays. */
    static int encoded(boolean stop) {
        Packing q = packing; if (q == null) return -1;
        if (stop) { q.no = true; try { q.by.join(); } catch (InterruptedException e) { Log.w("drawslop", e); } }
        int r = q.how; if (r != 101) packing = null; return r;
    }
    static boolean pack(String path, Bitmap b, float dpi, float quality, Packing q) {
        File to = new File(path), part = new File(path + ".new"); boolean ok = false; // whole or not at all: with a full disk the picture that was there stays
        try {
            try (OutputStream o = new Dots(new BufferedOutputStream(new FileOutputStream(part) { @Override public void write(byte[] d, int at, int n) throws IOException { if (q.no) throw new IOException("stopped"); super.write(d, at, n); } }), dpi, quality > 0)) { ok = b.compress(quality > 0 ? Bitmap.CompressFormat.JPEG : Bitmap.CompressFormat.PNG, quality > 0 ? Math.round(quality * 100) : 100, o); }
            ok = ok && !q.no && part.renameTo(to);
        } catch (IOException x) { ok = false; Log.w("drawslop", x); } finally { b.recycle(); if (!ok) part.delete(); }
        return ok;
    }
    /** Four sets of letters in one picture; cells and baseline follow the Windows font, so the interface lays out the same. */
    /** One letter beyond the plain ones; Android takes it from whatever font has it. o: how wide and high its picture is, and how far it goes on. */
    static byte[] letter(int code, int f, float dpi, float[] o) {
        float[] px = {13, 13, 21, 11}; int[] wt = {400, 600, 650, 500}; Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
        float z = px[f] * dpi; int h = (int) Math.ceil(z * 1.33f), base = Math.round(z * 1.079f); p.setTextSize(z); p.setTypeface(Typeface.create(Typeface.SANS_SERIF, wt[f], false));
        String s = new String(Character.toChars(code)); float adv = p.measureText(s); o[2] = adv; if (!p.hasGlyph(s)) return new byte[0];
        int w = (int) Math.ceil(adv) + 4; Bitmap b = Bitmap.createBitmap(w, h, Bitmap.Config.ALPHA_8); new Canvas(b).drawText(s, 2, base, p);
        byte[] raw = new byte[b.getRowBytes() * h], v = new byte[w * h]; b.copyPixelsToBuffer(ByteBuffer.wrap(raw)); for (int y = 0; y < h; y++) System.arraycopy(raw, y * b.getRowBytes(), v, y * w, w);
        o[0] = w; o[1] = h; return v;
    }
    static byte[] letters(int at, float dpi, float[] g) {
        Bitmap b = Bitmap.createBitmap(at, at, Bitmap.Config.ALPHA_8); Canvas c = new Canvas(b); Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
        float[] px = {13, 13, 21, 11}; int[] wt = {400, 600, 650, 500}; int x = 2, y = 2;
        for (int f = 0; f < 4; f++) {
            float z = px[f] * dpi; int h = (int) Math.ceil(z * 1.33f), base = Math.round(z * 1.079f); p.setTextSize(z); p.setTypeface(Typeface.create(Typeface.SANS_SERIF, wt[f], false));
            for (int i = 0; i < 95; i++) {
                String s = String.valueOf((char) (32 + i)); float adv = p.measureText(s); int w = (int) Math.ceil(adv) + 4; if (x + w + 2 > at) { x = 2; y += h + 3; }
                c.drawText(s, x + 2, y + base, p); float[] q = {(float) x / at, (float) y / at, (float) (x + w) / at, (float) (y + h) / at, w, h, adv}; System.arraycopy(q, 0, g, (f * 95 + i) * 7, 7); x += w + 2;
            }
            x = 2; y += h + 3;
        }
        byte[] o = new byte[b.getRowBytes() * at]; b.copyPixelsToBuffer(ByteBuffer.wrap(o)); return o;
    }
}
