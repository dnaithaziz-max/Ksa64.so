#include <mod/amlmod.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <dlfcn.h>
#include <time.h>

MYMOD(net.custom.slowmohud, SlowMoHUD, 2.0, Custom)

float* ms_fTimeScale = nullptr;
bool* m_UserPause = nullptr;
bool* m_CodePause = nullptr;

bool gSlowMo = false;
int gScreenW = 0;
int gScreenH = 0;
long long gLastTapMs = 0;

long long NowMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + (ts.tv_nsec / 1000000LL);
}

bool IsGamePaused() {
    if (m_UserPause && *m_UserPause) return true;
    if (m_CodePause && *m_CodePause) return true;
    return false;
}

void GetButtonBounds(int& left, int& top, int& w, int& h) {
    w = (int)(gScreenH * 0.095f);
    h = (int)(gScreenH * 0.072f);
    int cx = (int)(gScreenW * 0.72f);
    int cy = (int)(gScreenH * 0.085f);
    left = cx - (w / 2);
    top = cy - (h / 2);
}

void FillBox(int left, int top, int w, int h, float r, float g, float b, float a) {
    if (w <= 0 || h <= 0) return;
    int yBottom = gScreenH - (top + h);
    glScissor(left, yBottom, w, h);
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT);
}

void DrawHudButton() {
    if (gScreenW <= 0 || gScreenH <= 0 || IsGamePaused()) return;

    int left, top, w, h;
    GetButtonBounds(left, top, w, h);

    GLboolean wasScissor = glIsEnabled(GL_SCISSOR_TEST);
    GLint prevBox[4];
    GLfloat prevColor[4];
    glGetIntegerv(GL_SCISSOR_BOX, prevBox);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevColor);

    glEnable(GL_SCISSOR_TEST);

    // 1. Outer accent border (Gold-Amber when Slow-Mo ON, Gunmetal when OFF)
    if (gSlowMo) {
        FillBox(left - 2, top - 2, w + 4, h + 4, 1.0f, 0.76f, 0.12f, 1.0f);
    } else {
        FillBox(left - 2, top - 2, w + 4, h + 4, 0.45f, 0.52f, 0.60f, 0.85f);
    }

    // 2. Dark obsidian HUD card background
    FillBox(left, top, w, h, 0.07f, 0.08f, 0.11f, 0.92f);

    // 3. Bottom GTA V/VI Special Ability meter bar
    int barMargin = w / 7;
    int barH = (h / 11 > 3) ? (h / 11) : 3;
    int barY = top + h - barH - (h / 9);
    if (gSlowMo) {
        FillBox(left + barMargin, barY, w - (barMargin * 2), barH, 0.10f, 0.85f, 1.0f, 1.0f);
    } else {
        FillBox(left + barMargin, barY, w - (barMargin * 2), barH, 0.24f, 0.29f, 0.36f, 0.90f);
    }

    // 4. Crisp Hourglass Icon centered above the bar
    int iconW = (int)(h * 0.36f);
    int iconH = (int)(h * 0.46f);
    int ix = left + (w - iconW) / 2;
    int iy = top + (h - barH - iconH) / 2 - 1;
    int capH = (iconH / 6 > 2) ? (iconH / 6) : 2;

    float ir = gSlowMo ? 1.0f : 0.88f;
    float ig = gSlowMo ? 0.84f : 0.92f;
    float ib = gSlowMo ? 0.25f : 0.96f;

    // Top & bottom hourglass caps
    FillBox(ix, iy, iconW, capH, ir, ig, ib, 1.0f);
    FillBox(ix, iy + iconH - capH, iconW, capH, ir, ig, ib, 1.0f);

    // Upper & lower glass chambers + narrow center neck
    int midH = iconH - (capH * 2);
    int bodyInset = (iconW / 6 > 1) ? (iconW / 6) : 1;
    int neckInset = (iconW / 3 > 2) ? (iconW / 3) : 2;
    int neckH = (midH / 4 > 2) ? (midH / 4) : 2;
    int chamberH = (midH - neckH) / 2;

    FillBox(ix + bodyInset, iy + capH, iconW - (bodyInset * 2), chamberH, ir, ig, ib, 0.85f);
    FillBox(ix + neckInset, iy + capH + chamberH, iconW - (neckInset * 2), neckH, 0.15f, 0.88f, 1.0f, 1.0f);
    FillBox(ix + bodyInset, iy + capH + chamberH + neckH, iconW - (bodyInset * 2), chamberH, ir, ig, ib, 0.85f);

    glClearColor(prevColor[0], prevColor[1], prevColor[2], prevColor[3]);
    glScissor(prevBox[0], prevBox[1], prevBox[2], prevBox[3]);
    if (!wasScissor) glDisable(GL_SCISSOR_TEST);
}

DECL_HOOKv(AND_TouchEvent, int type, int num, int x, int y) {
    if (gScreenW > 0 && gScreenH > 0 && !IsGamePaused()) {
        int left, top, w, h;
        GetButtonBounds(left, top, w, h);
        int pad = 18;
        if (x >= (left - pad) && x <= (left + w + pad) && y >= (top - pad) && y <= (top + h + pad)) {
            if (type == 0 || type == 2) {
                long long now = NowMs();
                if (now - gLastTapMs > 250) {
                    gLastTapMs = now;
                    gSlowMo = !gSlowMo;
                    if (ms_fTimeScale) {
                        *ms_fTimeScale = gSlowMo ? 0.35f : 1.0f;
                    }
                }
            }
            return;
        }
    }
    AND_TouchEvent(type, num, x, y);
}

DECL_HOOK(EGLBoolean, My_eglSwapBuffers, EGLDisplay dpy, EGLSurface surface) {
    if (dpy != EGL_NO_DISPLAY && surface != EGL_NO_SURFACE) {
        eglQuerySurface(dpy, surface, EGL_WIDTH, &gScreenW);
        eglQuerySurface(dpy, surface, EGL_HEIGHT, &gScreenH);
        if (gSlowMo && ms_fTimeScale && !IsGamePaused()) {
            *ms_fTimeScale = 0.35f;
        }
        DrawHudButton();
    }
    return My_eglSwapBuffers(dpy, surface);
}

ON_MOD_LOAD() {
    void* hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) return;

    SETSYM_TO(ms_fTimeScale, hGTASA, "_ZN6CTimer13ms_fTimeScaleE");
    SETSYM_TO(m_UserPause, hGTASA, "_ZN6CTimer11m_UserPauseE");
    SETSYM_TO(m_CodePause, hGTASA, "_ZN6CTimer11m_CodePauseE");
    HOOKSYM(AND_TouchEvent, hGTASA, "_Z14AND_TouchEventiiii");

    void* pSwap = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if (pSwap) {
        HOOK(My_eglSwapBuffers, pSwap);
    }
}
