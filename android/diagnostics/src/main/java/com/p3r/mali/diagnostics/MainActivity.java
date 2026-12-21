package com.p3r.mali.diagnostics;

import android.app.Activity;
import android.content.*;
import android.graphics.*;
import android.os.*;
import android.util.Log;
import android.view.*;
import android.widget.*;
import java.time.Instant;

public final class MainActivity extends Activity implements ServiceConnection {
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Runnable timeout = () -> finishProbe("ERROR Không có phản hồi sau 30 giây.", null);
    private TextView status, report;
    private Button run, share;
    private ImageView preview;
    private boolean bound;
    private int generation;
    private String text;

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }

    private TextView label(String value, int size, int color) {
        TextView v = new TextView(this);
        v.setText(value);
        v.setTextSize(size);
        v.setTextColor(color);
        v.setPadding(0, dp(6), 0, dp(6));
        return v;
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(0xff091424);
        scroll.setOnApplyWindowInsetsListener((v, insets) -> {
            Insets i = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            v.setPadding(i.left, i.top, i.right, i.bottom);
            return insets;
        });
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(20), dp(20), dp(20), dp(24));
        scroll.addView(body);
        body.addView(label("P3R   /   MALI   ·   02", 13, 0xff69e6ed));
        body.addView(label("Vulkan Diagnostics", 27, Color.WHITE));
        body.addView(label(Build.MANUFACTURER + " " + Build.MODEL + "  ·  Android " + Build.VERSION.RELEASE,
                           15, 0xffadbed5));
        status = label("", 16, 0xff69e6ed);
        body.addView(status);
        LinearLayout buttons = new LinearLayout(this);
        run = new Button(this);
        run.setText(R.string.again);
        run.setOnClickListener(v -> startProbe());
        share = new Button(this);
        share.setText(R.string.share);
        share.setOnClickListener(v -> startActivity(Intent.createChooser(
            new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text), "Chia sẻ báo cáo")));
        for (Button b : new Button[]{run, share})
            buttons.addView(b, new LinearLayout.LayoutParams(0, dp(52), 1));
        body.addView(buttons);
        preview = new ImageView(this);
        preview.setContentDescription("Ảnh RGBA8 đọc lại từ Vulkan");
        body.addView(preview, new LinearLayout.LayoutParams(-1, dp(132)));
        body.addView(label("Ảnh thử ngoài màn hình. Kết quả không xác nhận game chạy được.", 14, 0xffadbed5));
        report = label("", 13, Color.WHITE);
        report.setTypeface(Typeface.MONOSPACE);
        report.setTextIsSelectable(true);
        body.addView(report);
        setContentView(scroll);
        startProbe();
    }

    private void startProbe() {
        generation++;
        share.setEnabled(false);
        run.setEnabled(false);
        preview.setVisibility(View.GONE);
        report.setText("");
        status.setText(R.string.running);
        bound = bindService(new Intent(this, ProbeService.class), this, BIND_AUTO_CREATE);
        if (bound) ui.postDelayed(timeout, 30000);
        else finishProbe("ERROR Không thể mở dịch vụ Vulkan.", null);
    }

    @Override public void onServiceConnected(ComponentName name, IBinder binder) {
        int current = generation;
        Message m = Message.obtain();
        m.replyTo = new Messenger(new Handler(Looper.getMainLooper(), result -> {
            if (bound && generation == current)
                finishProbe(result.getData().getString("text"), result.getData().getIntArray("pixels"));
            return true;
        }));
        try { new Messenger(binder).send(m); }
        catch (RemoteException e) { finishProbe("ERROR " + e, null); }
    }

    @Override public void onServiceDisconnected(ComponentName name) {
        if (bound) finishProbe("ERROR Tiến trình Vulkan đã dừng. Kiểm tra logcat.", null);
    }

    private void disconnect() {
        ui.removeCallbacks(timeout);
        if (bound) unbindService(this);
        bound = false;
    }

    private void finishProbe(String facts, int[] pixels) {
        disconnect();
        text = "P3R Vulkan Diagnostics 1.0\n" + Instant.now() + "\n" + Build.MANUFACTURER + " " +
            Build.MODEL + " SDK " + Build.VERSION.SDK_INT + "\n" + facts;
        report.setText(text);
        Log.i("MaliDiagnostics", text);
        boolean ok = facts.contains("buffer.fill=PASS") && facts.contains("render.rgba8=PASS");
        status.setText(ok ? "Buffer và ảnh thử khớp mẫu" : "Chưa xác minh được buffer và ảnh thử");
        if (pixels != null) {
            preview.setImageBitmap(Bitmap.createBitmap(pixels, 64, 64, Bitmap.Config.ARGB_8888));
            preview.setVisibility(View.VISIBLE);
        }
        share.setEnabled(true);
        run.setEnabled(true);
    }

    @Override protected void onDestroy() {
        disconnect();
        super.onDestroy();
    }
}
