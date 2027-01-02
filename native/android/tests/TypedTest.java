package app.drawslop;

/** javac -d DIR native/android/java/app/drawslop/Typed.java native/android/tests/TypedTest.java && java -cp DIR app.drawslop.TypedTest */
public class TypedTest {
    static String keys(String was, String now) { StringBuilder b = new StringBuilder(); Typed.change(was, now, c -> { if (c == 8) b.append('<'); else if (c == 13) b.append('|'); else b.appendCodePoint(c); }); return b.toString(); }
    static void same(String a, String b) { if (!a.equals(b)) { System.out.println("not the same: " + a + " and " + b); System.exit(1); } }
    public static void main(String[] v) {
        same(Typed.clean("Привет, Łódź Ελλ 水彩ブラシ 한글"), "Привет, Łódź Ελλ 水彩ブラシ 한글");
        same(Typed.clean("“a” – it’s\t\u2028\u007f"), "\"a\" - it's");
        same(Typed.clean("\ud800x"), "x"); // half a letter is none
        same(keys("", "вода"), "вода"); same(keys("вод", "вода"), "а"); same(keys("вада", "вода"), "<<<ода");
        same(keys("にほ", "日本"), "<<日本"); // a word spelled out becomes its signs
        same(keys("a\ud83d\ude00", "a\ud83d\ude01"), "<\ud83d\ude01"); // two that begin alike
        same(keys("ab", "ab\n"), "|"); same(keys("ab", ""), "<<");
        same(Typed.less("aж\ud83d\ude00", 1), "aж"); same(Typed.less("aж", 9), ""); same(Typed.less("ab", 0), "ab");
        System.out.println("what is typed: right");
    }
}
