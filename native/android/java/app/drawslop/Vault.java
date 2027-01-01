package app.drawslop;

import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;

/** The folder for backups, which can lie anywhere Android shows folders: on the tablet, on a card or stick, or of another app. See ds_backup in host.h.
    It has an address and no path, and every file in it has to be asked for. All but take() runs on a thread of the app that nobody waits for. */
class Vault {
    static class Doc { String id, name; boolean dir; long size; }
    /** A folder was picked: it stays within reach, also after a restart. Its address, a tab and its name. */
    static String take(Context c, Uri tree) {
        try {
            c.getContentResolver().takePersistableUriPermission(tree, Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            String n = null, id = DocumentsContract.getTreeDocumentId(tree);
            try (Cursor q = c.getContentResolver().query(DocumentsContract.buildDocumentUriUsingTree(tree, id), new String[]{Document.COLUMN_DISPLAY_NAME}, null, null, null)) { if (q != null && q.moveToFirst()) n = q.getString(0); } catch (Exception e) { Log.w("drawslop", e); }
            if (n == null || n.isEmpty()) n = id.substring(Math.max(id.lastIndexOf('/'), id.lastIndexOf(':')) + 1);
            return tree + "\t" + (n.isEmpty() ? "Folder" : n.replace('\n', ' '));
        } catch (Exception e) { Log.w("drawslop", e); return null; }
    }
    static int work(Context c, int what, String from, String to) {
        String place = what == 1 ? to : from; if (!place.startsWith("content://")) return -1;
        int k = place.indexOf('\n'); Uri tree = Uri.parse(k < 0 ? place : place.substring(0, k)); String rel = k < 0 ? "" : place.substring(k + 1);
        try { return new Vault(c, tree).go(what, rel, what == 1 ? from : to) ? 1 : 0; } catch (Exception | OutOfMemoryError e) { Log.w("drawslop", "backup " + what, e); return 0; }
    }

    final ContentResolver r; final Uri tree; final String root;
    Vault(Context c, Uri tree) { r = c.getContentResolver(); this.tree = tree; root = DocumentsContract.getTreeDocumentId(tree); }
    Uri uri(String id) { return DocumentsContract.buildDocumentUriUsingTree(tree, id); }
    boolean go(int what, String rel, String file) throws Exception {
        if (what == 0) { boolean may = false; for (UriPermission p : r.getPersistedUriPermissions()) may |= p.isWritePermission() && p.getUri().equals(tree); if (!may) return false; try (Cursor q = r.query(uri(root), new String[]{Document.COLUMN_DOCUMENT_ID}, null, null, null)) { return q != null && q.moveToFirst(); } }
        String[] v = rel.isEmpty() ? new String[0] : rel.split("/");
        if (what == 3) {
            String at = root; for (String n : v) { Doc d = find(at, n); if (d == null || !d.dir) return false; at = d.id; }
            StringBuilder s = new StringBuilder(); list(at, "", 0, s); try (OutputStream o = new FileOutputStream(file)) { o.write(s.toString().getBytes(StandardCharsets.UTF_8)); } return true;
        }
        if (v.length == 0) return false;
        String at = root, name = v[v.length - 1];
        for (int i = 0; i + 1 < v.length; i++) { Doc d = find(at, v[i]); if (d == null && what == 1) at = DocumentsContract.getDocumentId(made(at, Document.MIME_TYPE_DIR, v[i])); else if (d == null || !d.dir) return false; else at = d.id; }
        Doc old = find(at, name);
        if (what == 2) { if (old == null || old.dir) return false; try (InputStream i = r.openInputStream(uri(old.id))) { Main.copy(i, new File(file)); } return true; }
        // The new one is whole before the old one goes, and only then gets its name. Broken off in between, it is copied once more the next time.
        File f = new File(file); Doc half = find(at, name + ".part"); if (half != null) DocumentsContract.deleteDocument(r, uri(half.id));
        Uri part = made(at, "application/octet-stream", name + ".part");
        try {
            fill(part, f); if (old != null) DocumentsContract.deleteDocument(r, uri(old.id));
            try { Uri u = DocumentsContract.renameDocument(r, part, name); if (u == null || name.equals(nameOf(u))) return true; part = u; } catch (Exception e) { Log.w("drawslop", "no other name there: " + e.getMessage()); }
            // A place where nothing can be renamed: once more under the right name.
            Uri u = made(at, "application/octet-stream", name); fill(u, f); DocumentsContract.deleteDocument(r, part); return true;
        } catch (Exception e) { try { if (find(at, name) != null) DocumentsContract.deleteDocument(r, part); } catch (Exception x) { Log.w("drawslop", x); } throw e; }
    }
    Uri made(String at, String type, String name) throws IOException { Uri u = DocumentsContract.createDocument(r, uri(at), type, name); if (u == null) throw new IOException("could not make " + type); return u; }
    String nameOf(Uri u) { try (Cursor q = r.query(u, new String[]{Document.COLUMN_DISPLAY_NAME}, null, null, null)) { return q != null && q.moveToFirst() ? q.getString(0) : null; } }
    /** Writes it there and reads it again: not every place says so when it did not take all of it. */
    void fill(Uri u, File f) throws IOException {
        try (InputStream i = new FileInputStream(f); OutputStream o = r.openOutputStream(u, "wt")) { if (o == null) throw new IOException("not to be opened"); byte[] b = new byte[1 << 16]; for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n); }
        long n = 0; try (InputStream i = r.openInputStream(u)) { byte[] b = new byte[1 << 16]; for (int k; (k = i.read(b)) > 0; ) n += k; } if (n != f.length()) throw new IOException(n + " of " + f.length() + " bytes are there");
    }
    /** What is in a folder. One in the cloud first tells what it knows, and the rest a moment later. */
    List<Doc> in(String id) throws Exception {
        for (int k = 0; ; k++) try (Cursor q = r.query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id), new String[]{Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE}, null, null, null)) {
            if (q == null) throw new IOException("no list of the folder");
            Bundle x = q.getExtras(); if (k < 40 && x != null && x.getBoolean(DocumentsContract.EXTRA_LOADING)) { Thread.sleep(500); continue; }
            List<Doc> v = new ArrayList<>(); while (q.moveToNext()) { Doc d = new Doc(); d.id = q.getString(0); d.name = q.getString(1); d.dir = Document.MIME_TYPE_DIR.equals(q.getString(2)); d.size = q.isNull(3) ? 0 : q.getLong(3); if (d.name != null && d.name.indexOf('\n') < 0) v.add(d); } return v;
        }
    }
    Doc find(String at, String name) throws Exception { for (Doc d : in(at)) if (d.name.equals(name)) return d; return null; }
    void list(String id, String rel, int deep, StringBuilder s) throws Exception { if (deep > 4) return; for (Doc d : in(id)) if (d.dir) list(d.id, rel + d.name + "/", deep + 1, s); else s.append(d.size).append('\t').append(rel).append(d.name).append('\n'); }
}
