package app.drawslop;

/** What a keyboard on the glass wrote, as the app takes it. Apart from the screen, so that it can be tried without a tablet: native/android/tests/TypedTest.java. */
final class Typed {
    interface To { void key(int c); }
    /** Every script, as for_names() in src/lettering.blood. Only Latin letters came through here: on a tablet nobody could write a name, or a text, in Russian, Greek or Japanese. */
    static boolean taken(int c) { return c == '\n' || c >= 32 && c < 127 || c >= 160 && c < 0xd800 && c != 0x2028 && c != 0x2029 || c >= 0xe000 && c < 0xfffe || c >= 0x10000; }
    /** Letters that no field takes are left out, so that as many are taken back as were written. */
    static String clean(CharSequence s) {
        StringBuilder b = new StringBuilder();
        for (int i = 0, c; i < s.length(); i += Character.charCount(c)) {
            c = Character.codePointAt(s, i); if (c == 0x2018 || c == 0x2019) c = '\''; else if (c == 0x201c || c == 0x201d) c = '"'; else if (c == 0x2013 || c == 0x2014) c = '-';
            if (taken(c)) b.appendCodePoint(c);
        }
        return b.toString();
    }
    /** Turns the word `was` into `now` with as few keys as can be: 8 takes the last letter back. A letter of two halves (an emoji) is one letter. */
    static void change(String was, String now, To o) {
        int same = 0; while (same < was.length() && same < now.length() && was.charAt(same) == now.charAt(same)) same++;
        if (same > 0 && Character.isHighSurrogate(was.charAt(same - 1))) same--;
        for (int i = was.codePointCount(same, was.length()); i > 0; i--) o.key(8);
        for (int i = same, c; i < now.length(); i += Character.charCount(c)) { c = now.codePointAt(i); o.key(c == '\n' ? 13 : c); }
    }
    /** Without its last `n` letters. */
    static String less(String s, int n) { n = Math.min(Math.max(n, 0), s.codePointCount(0, s.length())); return s.substring(0, s.offsetByCodePoints(s.length(), -n)); }
}
