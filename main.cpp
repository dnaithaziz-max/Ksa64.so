#include <mod/amlmod.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <dlfcn.h>

MYMOD(net.custom.slowmohud, SlowMoHUD, 2.0, Custom)

float* ms_fTimeScale = nullptr;
bool* m_UserPause = nullptr;
bool* m_CodePause = nullptr;

bool gSlowMo = false;
int gScreenW = 0;
int gScreenH = 0;
int gCooldown = 0;

bool IsPaused() {
    if (m_UserPause && *m_UserPause) return true;
    if (m_CodePause && *m_CodePause) return true;
    return false;
}

void GetBtn(int& left, int& top, int& w, int& h) {
    w = (int)(gScreenH * 0.095f);
    h = (int)(gScreenH * 0.072f);
    int cx = (int)(gScreenW * 0.72f);
    int cy = (int)(gScreenH * 0.085f);
    left = cx - (w / 2);
    top = cy - (h / 2);
}

void Box(int left, int top, int w, int h, float r, float g, float b, float a) {
    if (w <= 0 || h <= 0) return;
    glScissor(left, gScreenH - (top + h), w, h);
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT);
}

void DrawHudButton() {
    if (gScreenW <= 0 || gScreenH <= 0 || IsPaused()) return;

    int left, top, w, h;
    GetBtn(left, top, w, h);

    GLboolean wasScissor = glIsEnabled(GL_SCISSOR_TEST);
    GLint prevBox[4];
    GLfloat prevColor[4];
    glGetIntegerv(GL_SCISSOR_BOX, prevBox);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevColor);
    glEnable(GL_SCISSOR_TEST);

    // Outer border (Gold when active, Steel when idle)
    if (gSlowMo) Box(left - 2, top - 2, w + 4, h + 4, 1.0f, 0.76f, 0.12f, 1.0f);
    else Box(left - 2, top - 2, w + 4, h + 4, 0.45f, 0.52f, 0.60f, 0.85f);

    // Dark HUD card background
    Box(left, top, w, h, 0.07f, 0.08f, 0.11f, 0.92f);

    // Bottom GTA V/VI ability meter bar
    int barM = w / 7;
    int barH = (h / 11 > 3) ? (h / 11) : 3;
    int barY = top + h - barH - (h / 9);
    if (gSlowMo) Box(left + barM, barY, w - (barM * 2), barH, 0.10f, 0.85f, 1.0f, 1.0f);
    else Box(left + barM, barY, w - (barM * 2), barH, 0.24f, 0.29f, 0.36f, 0.90f);

    // Hourglass icon
    int iconW = (int)(h * 0.36f);
    int iconH = (int)(h * 0.46f);
    int ix = left + (w - iconW) / 2;
    int iy = top + (h - barH - iconH) / 2 - 1;
    int capH = (iconH / 6 > 2) ? (iconH / 6) : 2;
    float ir = gSlowMo ? 1.0f : 0.88f;
    float ig = gSlowMo ? 0.84f : 0.92f;
    float ib = gSlowMo ? 0.25f : 0.96f;

    Box(ix, iy, iconW, capH, ir, ig, ib, 1.0f);
    Box(ix, iy + iconH - capH, iconW, capH, ir, ig, ib, 1.0f);

    int midH = iconH - (capH * 2);
    int bIn = (iconW / 6 > 1) ? (iconW / 6) : 1;
    int nIn = (iconW / 3 > 2) ? (iconW / 3) : 2;
    int nH = (midH / 4 > 2) ? (midH / 4) : 2;
    int cH = (midH - nH) / 2;

    Box(ix + bIn, iy + capH, iconW - (bIn * 2), cH, ir, ig, ib, 0.85f);
    Box(ix + nIn, iy + capH + cH, iconW - (nIn * 2), nH, 0.15f, 0.88f, 1.0f, 1.0f);
    Box(ix + bIn, iy + capH + cH + nH, iconW - (bIn * 2), cH, ir, ig, ib, 0.85f);

    glClearColor(prevColor[0], prevColor[1], prevColor[2], prevColor[3]);
    glScissor(prevBox[0], prevBox[1], prevBox[2], prevBox[3]);
    if (!wasScissor) glDisable(GL_SCISSOR_TEST);
}

DECL_HOOKv(AND_TouchEvent, int type, int num, int x, int y) {
    if (gScreenW > 0 && gScreenH > 0 && !IsPaused()) {
        int left, top, w, h;
        GetBtn(left, top, w, h);
        int pad = 20;
        if (x >= (left - pad) && x <= (left + w + pad) && y >= (top - pad) && y <= (top + h + pad)) {
            if ((type == 0 || type == 2) && gCooldown == 0) {
                gCooldown = 12;
                gSlowMo = !gSlowMo;
                if (ms_fTimeScale) *ms_fTimeScale = gSlowMo ? 0.35f : 1.0f;
            }
            return;
        }
    }
    AND_TouchEvent(type, num, x, y);
}

DECL_HOOK(EGLBoolean, My_eglSwapBuffers, EGLDisplay dpy, EGLSurface surface) {
    if (gCooldown > 0) gCooldown--;
    if (dpy != EGL_NO_DISPLAY && surface != EGL_NO_SURFACE) {
        eglQuerySurface(dpy, surface, EGL_WIDTH, &gScreenW);
        eglQuerySurface(dpy, surface, EGL_HEIGHT, &gScreenH);
        if (gSlowMo && ms_fTimeScale && !IsPaused()) *ms_fTimeScale = 0.35f;
        DrawHudButton();
    }
    return My_eglSwapBuffers(dpy, surface);
}

ON_MOD_LOAD() {
    void* hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) return;

    SET_TO(ms_fTimeScale, aml->GetSym(hGTASA, "_ZN6CTimer13ms_fTimeScaleE"));
    SET_TO(m_UserPause, aml->GetSym(hGTASA, "_ZN6CTimer11m_UserPauseE"));
    SET_TO(m_CodePause, aml->GetSym(hGTASA, "_ZN6CTimer11m_CodePauseE"));
    HOOKSYM(AND_TouchEvent, hGTASA, "_Z14AND_TouchEventiiii");

    void* pSwap = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if (pSwap) HOOK(My_eglSwapBuffers, pSwap);
}
