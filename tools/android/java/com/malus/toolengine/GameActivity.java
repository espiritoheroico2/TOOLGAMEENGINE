package com.malus.toolengine;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

/** Tela do jogo exportado: abre o game.zip na primeira execucao e entrega o resto para a SDL e para libmain.so. */
public class GameActivity extends SDLActivity {
    private static final String TAG = "ToolEngine";

    @Override
    protected void onCreate(Bundle state) {
        try {
            unpackGame();
        } catch (IOException | android.content.pm.PackageManager.NameNotFoundException e) {
            Log.e(TAG, "game.zip nao abriu", e);   // o jogo mostra o erro dele ao nao achar assets/
        }
        super.onCreate(state);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};   // a SDL esta ligada dentro da libmain.so
    }

    @Override
    protected String[] getArguments() {
        return new String[] {"--player", "--api", "vulkan"};
    }

    // A SDL giraria a tela pelo tamanho da janela do PC. Quem manda e o android:screenOrientation do manifesto (--orientation).
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
    }

    // Refaz a copia so quando o aplicativo muda: a marca guarda a hora da instalacao.
    private void unpackGame() throws IOException, android.content.pm.PackageManager.NameNotFoundException {
        final File root = getFilesDir();
        final String stamp = "installed-" + getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
        final File mark = new File(root, stamp);
        if (mark.exists()) return;
        for (String old : new String[] {"assets", "Data"}) deleteTree(new File(root, old));
        final String base = root.getCanonicalPath() + File.separator;
        final byte[] buffer = new byte[1 << 16];
        try (ZipInputStream zip = new ZipInputStream(getAssets().open("game.zip"))) {
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null;) {
                final File out = new File(root, entry.getName());
                if (!out.getCanonicalPath().startsWith(base)) throw new IOException("caminho fora da pasta: " + entry.getName());
                if (entry.isDirectory()) continue;
                final File dir = out.getParentFile();
                if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("pasta nao criada: " + dir);
                try (OutputStream to = new FileOutputStream(out)) {
                    copy(zip, to, buffer);
                }
            }
        }
        final File[] marks = root.listFiles((d, name) -> name.startsWith("installed-"));
        if (marks != null) for (File m : marks) m.delete();
        if (!mark.createNewFile()) throw new IOException("marca nao gravada");
    }

    private static void copy(InputStream from, OutputStream to, byte[] buffer) throws IOException {
        for (int n; (n = from.read(buffer)) > 0;) to.write(buffer, 0, n);
    }

    private static void deleteTree(File f) {
        final File[] inside = f.listFiles();
        if (inside != null) for (File x : inside) deleteTree(x);
        f.delete();
    }
}
