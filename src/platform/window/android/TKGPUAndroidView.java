package com.kerbot.tkgpu;

import android.content.Context;
import android.util.DisplayMetrics;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

/**
 * Drop-in Android SurfaceView host for TKGPU (libTKGPUCompat.so).
 * Bridges Surface lifecycle, multi-touch, soft keyboard input, and DisplayMetrics DPI.
 */
public class TKGPUAndroidView extends SurfaceView implements SurfaceHolder.Callback {
    static {
        System.loadLibrary("TKGPUCompat");
    }

    public static native void nativeAttachSurface(Surface surface, int width, int height, int dpi);
    public static native void nativeResize(int width, int height, int dpi);
    public static native void nativeTouch(int action, int x, int y, int pointerId);
    public static native void nativeScroll(int x, int y, int delta);
    public static native void nativeKey(int keycode, boolean down);
    public static native void nativeText(String utf8);

    private float lastTwoFingerY = 0f;

    public TKGPUAndroidView(Context context) {
        super(context);
        setFocusable(true);
        setFocusableInTouchMode(true);
        getHolder().addCallback(this);
    }

    private int currentDpi() {
        DisplayMetrics dm = getResources().getDisplayMetrics();
        return dm != null && dm.densityDpi > 0 ? dm.densityDpi : 160;
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        nativeAttachSurface(holder.getSurface(), getWidth(), getHeight(), currentDpi());
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        nativeResize(width, height, currentDpi());
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        nativeAttachSurface(null, 0, 0, currentDpi());
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int masked = event.getActionMasked();
        if (event.getPointerCount() >= 2 && masked == MotionEvent.ACTION_MOVE) {
            float avgY = 0.5f * (event.getY(0) + event.getY(1));
            if (lastTwoFingerY != 0f) {
                int dy = Math.round((avgY - lastTwoFingerY) * 2.0f);
                if (dy != 0) nativeScroll(Math.round(event.getX(0)), Math.round(avgY), dy);
            }
            lastTwoFingerY = avgY;
            return true;
        }
        lastTwoFingerY = 0f;
        int idx = event.getActionIndex();
        int pid = event.getPointerId(idx);
        nativeTouch(masked, Math.round(event.getX(idx)), Math.round(event.getY(idx)), pid);
        return true;
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event) {
        int uni = event.getUnicodeChar();
        if (uni >= 32) {
            nativeText(new String(Character.toChars(uni)));
            return true;
        }
        nativeKey(keyCode, true);
        return super.onKeyDown(keyCode, event);
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event) {
        nativeKey(keyCode, false);
        return super.onKeyUp(keyCode, event);
    }
}
