#include <mod/amlmod.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <dlfcn.h>

MYMOD(net.custom.slowmohud, SlowMoHUD, 1.0, Custom)

float* ms_fTimeScale = nullptr;
bool gSlowMo = false;
int gScreenW = 0;
int gScreenH = 0;

void GetButtonBounds(float& left, float& top, float& right, float& bottom) {
    float size = gScreenH * 0.085f;
    float cx = gScreenW * 0.50f;
    float cy = gScreenH * 0.085f;
    left = cx - (size * 0.5f);
    right = cx + (size * 0.5f);
    top = cy - (size * 0.5f);
    bottom = cy + (size * 0.5f);
}

void DrawHudButton() {
    if (gScreenW <= 0 || gScreenH <= 0) return;

    float left, top, right, bottom;
    GetButtonBounds(left, top, right, bottom);

    GLboolean wasScissor = glIsEnabled(GL_SCISSOR_TEST);
    GLint prevBox[4];
    GLfloat prevColor[4];
    glGetIntegerv(GL_SCISSOR_BOX, prevBox);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevColor);

    glEnable(GL_SCISSOR_TEST);

    int x = (int)left;
    int y = gScreenH - (int)bottom;
    int w = (int)(right - left);
    int h = (int)(bottom - top);

    glScissor(x - 3, y - 3, w + 6, h + 6);
    glClearColor(0.05f, 0.05f, 0.08f, 0.90f);
    glClear(GL_COLOR_BUFFER_BIT);

    glScissor(x, y, w, h);
    if (gSlowMo) {
        glClearColor(1.0f, 0.22f, 0.18f, 0.90f);
    } else {
        glClearColor(0.0f, 0.72f, 1.0f, 0.85f);
    }
    glClear(GL_COLOR_BUFFER_BIT);

    glClearColor(prevColor[0], prevColor[1], prevColor[2], prevColor[3]);
    glScissor(prevBox[0], prevBox[1], prevBox[2], prevBox[3]);
    if (!wasScissor) glDisable(GL_SCISSOR_TEST);
}

DECL_HOOKv(AND_TouchEvent, int type, int num, int x, int y) {
    if (gScreenW > 0 && gScreenH > 0) {
        float left, top, right, bottom;
        GetButtonBounds(left, top, right, bottom);
        float pad = 12.0f;
        if (x >= (left - pad) && x <= (right + pad) && y >= (top - pad) && y <= (bottom + pad)) {
            if (type == 2) {
                gSlowMo = !gSlowMo;
                if (ms_fTimeScale) {
                    *ms_fTimeScale = gSlowMo ? 0.35f : 1.0f;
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
        if (gSlowMo && ms_fTimeScale) {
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
    HOOKSYM(AND_TouchEvent, hGTASA, "_Z14AND_TouchEventiiii");

    void* pSwap = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if (pSwap) {
        HOOK(My_eglSwapBuffers, pSwap);
    }
}
