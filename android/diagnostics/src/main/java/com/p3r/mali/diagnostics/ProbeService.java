package com.p3r.mali.diagnostics;

import android.app.Service;
import android.content.Intent;
import android.os.*;
import java.nio.charset.StandardCharsets;

// Keep driver faults out of the UI process.
public final class ProbeService extends Service {
    private static native byte[] probe(int[] pixels);
    private final HandlerThread worker = new HandlerThread("Vulkan");

    @Override public void onCreate() {
        super.onCreate();
        worker.start();
    }

    @Override public IBinder onBind(Intent intent) {
        return new Messenger(new Handler(worker.getLooper(), request -> {
            Message result = Message.obtain();
            try {
                System.loadLibrary("probe");
                int[] pixels = new int[64 * 64];
                String text = new String(probe(pixels), StandardCharsets.UTF_8);
                result.getData().putString("text", text);
                if (text.contains("render.rgba8=")) result.getData().putIntArray("pixels", pixels);
            } catch (LinkageError e) {
                result.getData().putString("text", "ERROR " + e);
            }
            try { request.replyTo.send(result); } catch (RemoteException ignored) {}
            return true;
        })).getBinder();
    }

    @Override public void onDestroy() {
        worker.quitSafely();
        super.onDestroy();
    }
}
