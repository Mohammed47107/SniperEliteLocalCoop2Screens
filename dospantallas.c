/* SniperElite.DosPantallas.asi - coop local de Sniper Elite (2005, Steam) en dos monitores
 *
 * Una sola copia del juego. En el coop local el juego dibuja las dos vistas mezcladas en pasadas (mundo,
 * efectos, HUD), cada una en su trozo de pantalla. Todo cambio de vista al dibujar pasa por 0x48b270 ->
 * 0x485200: ahi se cambia tambien de lienzo, y cada vista ocupa la imagen entera (p. ej. 1920x1080):
 *   - vista 0 (jugador 1): la imagen normal del juego, con menus y avisos encima;
 *   - vista 1 (jugador 2): un lienzo propio con su profundidad, que al presentar va al otro monitor.
 * Cuando hay una sola imagen (menus, cinematicas, videos, cargas) se copia igual a los dos monitores.
 * No necesita SniperElite.Coop.asi para cargar, pero es el que activa el coop de dos jugadores.
 *
 * Compilar (MinGW 32 bits): ver build.bat
 */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <share.h>

#define VERSION "2.0"

/* ---- Direcciones del exe de Steam ---- */
#define G32(a)        (*(volatile DWORD *)(a))
#define G8(a)         (*(volatile BYTE *)(a))
#define A_DEVICE      0x7a3454   /* IDirect3DDevice8 */
#define A_PP          0x7a33c8   /* D3DPRESENT_PARAMETERS del juego */
#define A_HWND        0x7a32b8
#define A_WINDOWED    0x818600   /* opcion -windowed */
#define A_LOCALS      0x7adb10   /* jugadores locales (array de punteros) */
#define A_NLOCALS     0x7adb14
#define A_VIEWS       0x7716f8   /* vistas, 0x74 bytes cada una */
#define A_CURVIEW     0x756e44
#define A_NVIEWS      0x756e48
#define A_CURIDX      0x756e4c
#define A_DIRTY       0x756e54
#define A_VIEWBIT     0x7716d8
#define A_MENU        0x7adb1a   /* menu en partida (pausa, mapa) */
#define A_LOADING     0x768be4   /* escena de video/animacion sin jugadores */
#define A_CUTSCENE    0x7d841c   /* cinematica activa */

/* Metodos (indice en la vtabla) de Direct3D 8 */
#define DEV_CREATECHAIN 13
#define DEV_GETBB       16
#define DEV_CREATERT    25
#define DEV_CREATEDS    26
#define DEV_COPYRECTS   28
#define DEV_SETRT       31
#define DEV_GETRT       32
#define DEV_GETDS       33
#define DEV_CLEAR       36
#define SC_PRESENT      3
#define SC_GETBB        4
#define COM_RELEASE     2
#define VT(o, i) ((*(void ***)(o))[i])

typedef HRESULT (WINAPI *PFN_CREATECHAIN)(void *, void *, void **);
typedef HRESULT (WINAPI *PFN_DEVGETBB)(void *, UINT, int, void **);
typedef HRESULT (WINAPI *PFN_COPYRECTS)(void *, void *, const RECT *, UINT, void *, const POINT *);
typedef HRESULT (WINAPI *PFN_SCPRESENT)(void *, const RECT *, const RECT *, HWND, const void *);
typedef HRESULT (WINAPI *PFN_SCGETBB)(void *, UINT, int, void **);
typedef ULONG   (WINAPI *PFN_RELEASE)(void *);
typedef HRESULT (WINAPI *PFN_CREATERT)(void *, UINT, UINT, DWORD, DWORD, BOOL, void **);
typedef HRESULT (WINAPI *PFN_CREATEDS)(void *, UINT, UINT, DWORD, DWORD, void **);
typedef HRESULT (WINAPI *PFN_SETRT)(void *, void *, void *);
typedef HRESULT (WINAPI *PFN_GETSURF)(void *, void **);
typedef HRESULT (WINAPI *PFN_CLEAR)(void *, DWORD, const void *, DWORD, DWORD, float, DWORD);

typedef struct {
    UINT w, h; DWORD fmt; UINT count; DWORD ms, swap; HWND hwnd; BOOL windowed, autods;
    DWORD dsfmt, flags; UINT refresh, interval;
} PP8;

static char g_dir[MAX_PATH], g_ini[MAX_PATH], g_logPath[MAX_PATH];
static HINSTANCE g_inst;
static int g_log = 1, g_menus = 1, g_zoneAny, g_swap, g_clip = 1, g_monIdx;
static char g_p2Profile[32];         /* [Jugador2] Perfil: nombre; vacio = otro cualquiera */
static RECT g_rMain, g_rSecond;    /* monitor de la ventana del juego / de la ventana del jugador 2 */
static HWND g_wnd2;
static void *g_chain;
static int g_chainFailed, g_copyErrs, g_chainOnce;   /* g_chainOnce: ya funciono alguna vez */
static volatile DWORD g_layoutN = 1;   /* "cuantos jugadores" para vistas, HUD y miras: 1 = formato completo */
static int g_dual;                 /* partida de dos jugadores con una imagen completa para cada uno */
static DWORD g_frames, g_dualFrames, g_t0;

static void logf_(const char *fmt, ...)
{
    FILE *f; va_list ap; SYSTEMTIME t;
    if (!g_log || !(f = _fsopen(g_logPath, "a", _SH_DENYNO))) return;
    GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

/* ---- Perfil del jugador 2 ----
 * Los perfiles cargados estan en 0x7e41e8 (32 de 0x103c bytes: nombre UTF-16 al principio, valido en +0xfad,
 * sensibilidad y demas opciones de control desde +0x64). La ranura de cada jugador esta en *(0x7e2e58)[0/1];
 * la del jugador 2 nunca se elige en PC y se queda en 0, que puede ser la misma del jugador 1. */
#define PROF(i) ((BYTE *)0x7e41e8 + (i) * 0x103c)
static void prof_name(int i, char *out)
{
    if (i < 0 || i >= 32 || !PROF(i)[0xfad]) { strcpy(out, "?"); return; }
    if (!WideCharToMultiByte(CP_ACP, 0, (WCHAR *)PROF(i), 21, out, 31, NULL, NULL)) out[0] = 0;
    out[21] = 0;
}
static void fix_p2_profile(void)
{
    static int warned;
    int *h = (int *)G32(0x7e2e58), i, pick = -1;
    char a[32], b[32];
    if (!h || G32(0x7e33b0) != 2 || h[0] < 0 || h[0] >= 32) return;
    if (g_p2Profile[0])
        for (i = 0; i < 32; i++) {
            if (i == h[0] || !PROF(i)[0xfad]) continue;
            prof_name(i, b);
            if (!lstrcmpiA(b, g_p2Profile)) { pick = i; break; }
        }
    if (pick < 0) {
        if (g_p2Profile[0] && !warned) { warned = 1; logf_("perfil \"%s\" no disponible para el jugador 2 (no existe o es el del jugador 1)", g_p2Profile); }
        if (h[1] != h[0] && h[1] >= 0 && h[1] < 32 && PROF(h[1])[0xfad]) return;   /* ya es distinto */
        for (i = 0; i < 32 && pick < 0; i++) if (i != h[0] && PROF(i)[0xfad]) pick = i;
    }
    if (pick < 0) {
        if (!warned) { warned = 1; logf_("AVISO: solo hay un perfil; crea otro en el juego para el jugador 2"); }
        return;
    }
    if (pick == h[1]) return;
    h[1] = pick;
    prof_name(h[0], a); prof_name(pick, b);
    logf_("perfiles: jugador 1 = %s (sensibilidad %.2f), jugador 2 = %s (sensibilidad %.2f)", a,
          *(float *)(PROF(h[0]) + 0x68), b, *(float *)(PROF(pick) + 0x68));
}

/* ---- Segunda ventana ---- */
static LRESULT CALLBACK wnd2_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;   /* el juego nunca pierde el foco por esta ventana */
    case WM_CLOSE:         return 0;
    case WM_SETCURSOR:     SetCursor(NULL); return TRUE;
    case WM_ERASEBKGND:    return 1;
    }
    return DefWindowProcA(h, m, w, l);
}

static void make_window(HWND owner)
{
    WNDCLASSA wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wnd2_proc; wc.hInstance = g_inst; wc.lpszClassName = "SEDosPantallas";
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassA(&wc);
    /* con dueno: se minimiza y pasa al frente junto con la ventana del juego */
    g_wnd2 = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, "SEDosPantallas", "Sniper Elite - Jugador 2", WS_POPUP,
                             g_rSecond.left, g_rSecond.top, g_rSecond.right - g_rSecond.left,
                             g_rSecond.bottom - g_rSecond.top, owner, NULL, g_inst, NULL);
    if (g_wnd2) ShowWindow(g_wnd2, SW_SHOWNOACTIVATE);
    logf_("ventana del jugador 2: %p en (%ld,%ld)", g_wnd2, g_rSecond.left, g_rSecond.top);
}

/* Ventana del juego sin bordes ocupando su monitor; raton encerrado en ella mientras tiene el foco */
static void keep_main_window(void)
{
    static int clipped;
    HWND h = (HWND)G32(A_HWND);
    LONG st;
    RECT r;
    if (!h || !IsWindow(h)) return;
    if (IsIconic(h)) { if (clipped) { ClipCursor(NULL); clipped = 0; } return; }
    st = GetWindowLongA(h, GWL_STYLE);
    GetWindowRect(h, &r);
    if ((st & 0x00CF0000) || !EqualRect(&r, &g_rMain)) {
        SetWindowLongA(h, GWL_STYLE, st & ~0x00CF0000);
        SetWindowPos(h, NULL, g_rMain.left, g_rMain.top, g_rMain.right - g_rMain.left, g_rMain.bottom - g_rMain.top,
                     SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
    }
    if (g_clip && GetForegroundWindow() == h) { ClipCursor(&g_rMain); clipped = 1; }
    else if (clipped) { ClipCursor(NULL); clipped = 0; }
}

/* ---- Segunda imagen ---- */
static void release_chain(void)
{
    if (g_chain) { ((PFN_RELEASE)VT(g_chain, COM_RELEASE))(g_chain); g_chain = NULL; }
}

static int ensure_chain(void)
{
    void *dev = (void *)G32(A_DEVICE);
    PP8 pp;
    HRESULT hr;
    if (g_chain) return 1;
    if (!dev || g_chainFailed) return 0;
    memcpy(&pp, (void *)A_PP, sizeof pp);
    if (!pp.windowed) { g_chainFailed = 1; logf_("ERROR: el juego esta en pantalla completa exclusiva"); return 0; }
    if (!g_wnd2) make_window((HWND)G32(A_HWND));
    if (!g_wnd2) { g_chainFailed = 1; return 0; }
    pp.count = 1; pp.ms = 0; pp.swap = 1 /* DISCARD */; pp.hwnd = g_wnd2; pp.autods = FALSE;
    pp.dsfmt = 0; pp.flags = 0; pp.refresh = 0;
    pp.interval = 0x80000000;      /* inmediato: la espera de sincronia ya la hace la ventana del juego */
    hr = ((PFN_CREATECHAIN)VT(dev, DEV_CREATECHAIN))(dev, &pp, &g_chain);
    if (FAILED(hr) || !g_chain) {
        memcpy(&pp, (void *)A_PP, sizeof pp);
        pp.count = 1; pp.ms = 0; pp.swap = 1; pp.hwnd = g_wnd2; pp.autods = FALSE; pp.dsfmt = 0; pp.flags = 0; pp.refresh = 0; pp.interval = 0;
        g_chain = NULL;
        hr = ((PFN_CREATECHAIN)VT(dev, DEV_CREATECHAIN))(dev, &pp, &g_chain);
    }
    logf_("segunda imagen %ux%u formato %lu (suavizado del juego %lu): hr %08lx", pp.w, pp.h, pp.fmt, ((PP8 *)A_PP)->ms, hr);
    if (FAILED(hr) || !g_chain) { g_chain = NULL; if (!g_chainOnce) { g_chainFailed = 1; ShowWindow(g_wnd2, SW_HIDE); } return 0; }
    g_chainOnce = 1;
    return 1;
}

static void rel(void **p) { if (*p) { ((PFN_RELEASE)VT(*p, COM_RELEASE))(*p); *p = NULL; } }

/* ---- Lienzo del jugador 2 ---- */
static void *g_rt2, *g_ds2;        /* imagen y profundidad propias */
static void *g_mainRT, *g_mainDS;  /* las del juego, guardadas mientras se dibuja en el lienzo */
static int g_on2, g_drawn2, g_rtFailed;

/* Los efectos de pantalla guardan el fotograma anterior (desenfoque de movimiento, 0x49c040) o reutilizan la
 * copia del mismo fotograma (mira, distorsion). Cada vista necesita la suya: se intercambian al cambiar. */
static const struct { DWORD addr; int size; } g_fx[] = {
    {0x7acfb8, 4}, {0x7acfbc, 4},    /* tamano de la copia */
    {0x7acfcc, 4}, {0x7acfd8, 4},    /* textura y su superficie */
    {0x757364, 1},                   /* 1 = no hay copia valida */
    {0x7acff0, 4}, {0x7acff4, 4}, {0x7acff8, 4},   /* fotograma de la ultima copia */
};
#define NFX (sizeof g_fx / sizeof *g_fx)
static DWORD g_fxOther[NFX] = {0, 0, 0, 0, 1, 0xffffffff, 0xffffffff, 0xffffffff};
static void swap_fx(void)
{
    unsigned k;
    for (k = 0; k < NFX; k++) {
        DWORD t = 0;
        memcpy(&t, (void *)g_fx[k].addr, g_fx[k].size);
        memcpy((void *)g_fx[k].addr, &g_fxOther[k], g_fx[k].size);
        g_fxOther[k] = t;
    }
}

static int ensure_rt(void)
{
    void *dev = (void *)G32(A_DEVICE);
    PP8 *pp = (PP8 *)A_PP;
    HRESULT h1, h2 = E_FAIL;
    if (g_rt2) return 1;
    if (g_rtFailed) return 0;
    h1 = ((PFN_CREATERT)VT(dev, DEV_CREATERT))(dev, pp->w, pp->h, pp->fmt, pp->ms, FALSE, &g_rt2);
    if (SUCCEEDED(h1)) h2 = ((PFN_CREATEDS)VT(dev, DEV_CREATEDS))(dev, pp->w, pp->h, pp->dsfmt, pp->ms, &g_ds2);
    logf_("lienzo del jugador 2: %ux%u profundidad %lu: %08lx %08lx", pp->w, pp->h, pp->dsfmt, h1, h2);
    if (FAILED(h1) || FAILED(h2)) { rel(&g_rt2); rel(&g_ds2); g_rtFailed = 1; return 0; }
    return 1;
}

static int dual_now(void)
{
    return g_dual && G32(A_NLOCALS) == 2 && G32(A_NVIEWS) == 2 && !G32(A_CUTSCENE) && !G8(A_LOADING);
}

/* cambia de lienzo; no toca nada si el juego esta dibujando en una textura suya (sombras, efectos) */
static void set_canvas(int two)
{
    void *dev = (void *)G32(A_DEVICE), *cur = NULL, *bb = NULL;
    HRESULT hr;
    if (two == g_on2) return;
    if (two && !ensure_rt()) return;
    if (FAILED(((PFN_GETSURF)VT(dev, DEV_GETRT))(dev, &cur)) || !cur) return;
    if (two) {
        ((PFN_DEVGETBB)VT(dev, DEV_GETBB))(dev, 0, 0, &bb);
        if (cur != bb) { rel(&cur); rel(&bb); return; }
        rel(&bb);
        g_mainRT = cur;                      /* se queda la referencia hasta volver */
        g_mainDS = NULL;
        ((PFN_GETSURF)VT(dev, DEV_GETDS))(dev, &g_mainDS);
        hr = ((PFN_SETRT)VT(dev, DEV_SETRT))(dev, g_rt2, g_ds2);
        if (FAILED(hr)) {
            if (g_copyErrs++ < 5) logf_("ERROR al cambiar de lienzo: %08lx", hr);
            rel(&g_mainRT); rel(&g_mainDS); return;
        }
        g_on2 = 1;
        if (!g_drawn2) {                     /* primera vez en este fotograma: limpiar */
            ((PFN_CLEAR)VT(dev, DEV_CLEAR))(dev, 0, NULL, 1 | 2 | (G8(0x7a345a) ? 4 : 0), 0, 1.0f, 0);
            g_drawn2 = 1;
        }
    } else {
        int mine = cur == g_rt2;
        rel(&cur);
        if (!mine) return;
        ((PFN_SETRT)VT(dev, DEV_SETRT))(dev, g_mainRT, g_mainDS);
        rel(&g_mainRT); rel(&g_mainDS);
        g_on2 = 0;
    }
    swap_fx();
}

/* copia una imagen (la del juego si es NULL) a la ventana del segundo monitor */
static int copy_to_second(void *from)
{
    void *dev = (void *)G32(A_DEVICE), *src = NULL, *dst = NULL;
    HRESULT h1 = S_OK, h2, h3 = E_FAIL;
    if (!ensure_chain()) return 0;
    if (!from) h1 = ((PFN_DEVGETBB)VT(dev, DEV_GETBB))(dev, 0, 0, &src);
    h2 = ((PFN_SCGETBB)VT(g_chain, SC_GETBB))(g_chain, 0, 0, &dst);
    if (SUCCEEDED(h1) && SUCCEEDED(h2) && (from || src) && dst)
        h3 = ((PFN_COPYRECTS)VT(dev, DEV_COPYRECTS))(dev, from ? from : src, NULL, 0, dst, NULL);
    rel(&src); rel(&dst);
    if (FAILED(h3) && g_copyErrs++ < 5) logf_("ERROR al copiar la imagen: %08lx %08lx %08lx", h1, h2, h3);
    return SUCCEEDED(h3);
}

/* ---- Ganchos del juego ---- */
typedef void (__cdecl *PFN_VOID)(void);
static PFN_VOID oPresent, oVideoInit, oApplyView, oEffects, oScope;

static void select_view(int i)               /* como hace el juego en cada pasada */
{
    if ((int)G32(A_CURIDX) != i) {
        G32(A_CURVIEW) = A_VIEWS + i * 0x74;
        G32(A_CURIDX) = i;
        G8(A_DIRTY) = 1;
        G8(A_VIEWBIT) = (BYTE)(1 << i);
    }
    ((void (__cdecl *)(void))0x48b270)();    /* termina lo pendiente y aplica la vista */
}

static void __cdecl hkApplyView(void)        /* 0x485200: zona de dibujo y matrices de la vista activa */
{
    set_canvas(G32(A_CURIDX) == 1 && dual_now());
    oApplyView();
}

/* 0x41f500: efectos de pantalla completa. El juego los pone una vez sobre toda la pantalla; con dos lienzos
 * hay que ponerlos en cada uno. El de la mira (0x41ff40) ya recorre las vistas: solo la ultima vez. */
static int g_skipScope;
static void __cdecl hkEffects(void)
{
    if (!dual_now() || !ensure_rt()) { oEffects(); return; }
    select_view(1); g_skipScope = 1; oEffects();
    select_view(0); g_skipScope = 0; oEffects();
    select_view(0);
}
static void __cdecl hkScope(void)
{
    if (!dual_now()) { oScope(); return; }
    if (g_skipScope) return;
    oScope();
    select_view(0);
}

/* sustituye al bucle 0x4a20e5..0x4a213c (HUD de cada jugador) */
void __cdecl render_views(void)
{
    int i, n = (int)G32(A_NLOCALS), dual = dual_now();
    for (i = 0; i < n; i++) {
        void *pl = ((void **)G32(A_LOCALS))[i];
        select_view(i);
        ((void (__fastcall *)(void *, void *))VT(pl, 4))(pl, NULL);
    }
    if (dual) { select_view(0); g_dualFrames++; }   /* lo que sigue (menus, avisos) va con el jugador 1 */
}
extern void stub_views(void);
__asm__(".text\n.globl _stub_views\n_stub_views:\n"
        "  pushl %ebx\n  pushl %esi\n  pushl %edi\n  pushl %ebp\n"
        "  call _render_views\n"
        "  popl %ebp\n  popl %edi\n  popl %esi\n  popl %ebx\n"
        "  pushl $0x4a213d\n  ret\n");

static void __cdecl hkPresent(void)
{
    int show;
    set_canvas(0);
    if (g_frames % 30 == 0) { keep_main_window(); if (G32(A_NLOCALS) == 2) fix_p2_profile(); }
    /* con el menu abierto (si MenusEnAmbos) o una sola imagen, lo mismo en los dos monitores */
    show = copy_to_second(g_drawn2 && !(g_menus && G8(A_MENU)) ? g_rt2 : NULL);
    g_drawn2 = 0;
    oPresent();
    if (show && g_chain) {
        HRESULT hr = ((PFN_SCPRESENT)VT(g_chain, SC_PRESENT))(g_chain, NULL, NULL, NULL, NULL);
        if (FAILED(hr) && g_copyErrs++ < 5) logf_("ERROR al presentar la segunda imagen: %08lx", hr);
    }
    if (++g_frames % 1800 == 0) {
        DWORD t = GetTickCount();
        logf_("%lu fotogramas (%.1f por segundo), %lu con dos vistas, modo %lu", g_frames,
              t != g_t0 ? 1800000.0 / (t - g_t0) : 0.0, g_dualFrames, G32(0x7e33b0));
        g_t0 = t;
    }
}

static void __cdecl hkVideoInit(void)     /* 0x622b00: antes de crear la ventana y Direct3D */
{
    G8(A_WINDOWED) = 1;                   /* dos monitores exige modo ventana */
    logf_("modo ventana forzado");
    oVideoInit();
}

typedef void (__cdecl *PFN_MKLOCALS)(int);
static PFN_MKLOCALS oMkLocals;
static void __cdecl hkMkLocals(int n)     /* 0x4a0f00: crea los jugadores locales y su HUD */
{
    /* no vale mirar g_chain: el juego reinicia Direct3D justo antes y en este momento esta suelta */
    g_dual = n == 2 && g_chainOnce && !g_chainFailed;
    g_layoutN = g_dual ? 1 : n;
    logf_("jugadores locales: %d -> %s", n, g_dual ? "una pantalla completa para cada uno" : "imagen normal");
    if (n == 2) fix_p2_profile();
    oMkLocals(n);
}

typedef void (__cdecl *PFN_RESET)(int);
static PFN_RESET oReset;
static void __cdecl hkReset(int a)        /* 0x487b90: Reset del dispositivo; antes hay que soltar lo nuestro */
{
    void *t;
    set_canvas(0);
    release_chain();
    rel(&g_rt2); rel(&g_ds2); g_rtFailed = 0; g_drawn2 = 0;
    /* copia del fotograma anterior del jugador 2 (la activa la suelta el propio juego) */
    t = (void *)g_fxOther[3]; rel(&t);
    t = (void *)g_fxOther[2]; rel(&t);
    g_fxOther[2] = g_fxOther[3] = 0; g_fxOther[4] = 1;
    logf_("reinicio de Direct3D (%lux%lu)", G32(A_PP), G32(A_PP + 4));
    oReset(a);
}

/* ---- Zonas de la mision que esperan a los dos jugadores ----
 * Con ZonasConUno=1 basta un jugador; siempre se anota en el log cual falta. */
typedef struct { void *list; DWORD bucket; void *node; } PIter;      /* recorrido de jugadores (0x75a4e4) */
static float *entity_pos(BYTE *e)
{
    BYTE *b = e + *(int *)(*(BYTE **)(e + 4) + 8) + 4;
    return ((float *(__thiscall *)(void *))VT(b, 1))(b);
}
static int alive(BYTE *e) { return *(float *)(e + *(int *)(*(BYTE **)(e + 4) + 8) + 0x30) > 0.f; }
static int players(BYTE **out, int max)
{
    PIter it; int n = 0;
    ((void (__thiscall *)(PIter *, void *))0x4a5c70)(&it, (void *)0x75a4e4);
    while (it.node && n < max) {
        out[n++] = ((BYTE *(__thiscall *)(PIter *))0x4a5c20)(&it);
        ((void (__thiscall *)(PIter *))0x56b720)(&it);
    }
    return n;
}
static int local_two(void) { return G32(0x7e33b0) == 2 && G32(A_NLOCALS) == 2; }
static int log_turn(void *zone)               /* una linea por zona cada 15 s */
{
    static struct { void *z; DWORD t; } seen[64];
    DWORD now = GetTickCount();
    int i, old = 0;
    for (i = 0; i < 64; i++) {
        if (seen[i].z == zone) { if (now - seen[i].t < 15000) return 0; seen[i].t = now; return 1; }
        if (seen[i].t < seen[old].t) old = i;
    }
    seen[old].z = zone; seen[old].t = now;
    return 1;
}

/* zona de volumen que exige a todos y hay alguno fuera (0x594d39). Devuelve 1 para darla por cumplida */
int __cdecl zone_wait(BYTE *z)
{
    BYTE *p[8];
    int i, n, in = 0, out = 0;
    float *box = (float *)(z + 0x20);         /* x min, x max, y min, y max, z min, z max */
    if (!local_two()) return 0;
    n = players(p, 8);
    for (i = 0; i < n; i++) {
        if (!((char (__thiscall *)(void *, void *))0x5954d0)(z, p[i])) continue;
        if (((char (__thiscall *)(void *, float *))0x412dc0)(box, entity_pos(p[i]))) in++; else out++;
    }
    if (in && out && log_turn(z))
        logf_("mision: una zona espera a los dos jugadores (falta uno) en (%.0f, %.0f, %.0f)%s",
              (box[0] + box[1]) / 2, (box[2] + box[3]) / 2, (box[4] + box[5]) / 2, g_zoneAny ? "; se da por cumplida" : "");
    return g_zoneAny && in > 0;
}
extern void stub_zone(void);
__asm__(".text\n.globl _stub_zone\n_stub_zone:\n"
        "  pushl %eax\n  pushl %ecx\n  pushl %edx\n"
        "  pushl %esi\n  call _zone_wait\n  addl $4, %esp\n  testb %al, %al\n"
        "  popl %edx\n  popl %ecx\n  popl %eax\n"
        "  setne 0x13(%esp)\n"
        "  pushl $0x594d3e\n  ret\n");

/* zona de proximidad (0x593580): con +0x34 == 0 exige que esten juntos (a menos de +0x2c metros) */
typedef void (__fastcall *PFN_PROX)(BYTE *, void *);
static PFN_PROX oProx;
static void __fastcall hkProx(BYTE *z, void *unused)
{
    BYTE *p[8];
    int i, n, near1 = 0;
    float *c = (float *)(z + 0x20), r = *(float *)(z + 0x2c), d2 = 0.f;
    if (!local_two() || *(DWORD *)(z + 0x34) != 0 || !(z[0x10] & 1) || (z[0x31] && z[0x30])) { oProx(z, unused); return; }
    n = players(p, 8);
    if (n == 2 && alive(p[0]) && alive(p[1])) {
        float *a = entity_pos(p[0]), *b = entity_pos(p[1]);
        d2 = (a[0]-b[0])*(a[0]-b[0]) + (a[1]-b[1])*(a[1]-b[1]) + (a[2]-b[2])*(a[2]-b[2]);
        for (i = 0; i < 2; i++) {
            float *q = i ? b : a, e = (q[0]-c[0])*(q[0]-c[0]) + (q[1]-c[1])*(q[1]-c[1]) + (q[2]-c[2])*(q[2]-c[2]);
            if (e < (r + 10.f) * (r + 10.f)) near1 = 1;
        }
        if (near1 && d2 > r * r && log_turn(z))
            logf_("mision: una zona exige a los jugadores juntos (radio %.0f m, condicion %ld) en (%.0f, %.0f, %.0f)%s",
                  r, *(long *)(z + 0x38), c[0], c[1], c[2], g_zoneAny ? "; no se exige" : "");
    }
    if (g_zoneAny) { *(DWORD *)(z + 0x34) = 1; oProx(z, unused); *(DWORD *)(z + 0x34) = 0; }
    else oProx(z, unused);
}

/* ---- Instalacion ---- */
/* callAt: posicion de un "call rel32" dentro de los bytes copiados (-1 = ninguno) */
static void *detour(DWORD addr, void *hook, int len, int callAt)
{
    BYTE *src = (BYTE *)addr, *tr;
    DWORD old;
    tr = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return NULL;
    memcpy(tr, src, len);
    if (callAt >= 0) *(DWORD *)(tr + callAt + 1) += (DWORD)src - (DWORD)tr;
    tr[len] = 0xE9; *(DWORD *)(tr + len + 1) = (DWORD)(src + len) - (DWORD)(tr + len + 5);
    VirtualProtect(src, len, PAGE_EXECUTE_READWRITE, &old);
    src[0] = 0xE9; *(DWORD *)(src + 1) = (DWORD)hook - (DWORD)(src + 5);
    memset(src + 5, 0x90, len - 5);
    VirtualProtect(src, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), src, len);
    return tr;
}

/* zonas de la mision que esperan a los dos: se instala solo si su sitio esta como se espera */
static void install_zones(void)
{
    static const BYTE eZone[] = {0xc6, 0x44, 0x24, 0x13, 0x00}, eProx[] = {0x83, 0xec, 0x20, 0x56, 0x8b, 0xf1};
    BYTE *p = (BYTE *)0x593580;
    DWORD old;
    int ok = 0;
    if (!memcmp((void *)0x594d39, eZone, 5)) { detour(0x594d39, (void *)stub_zone, 5, -1); ok |= 1; }
    if (!memcmp(p, eProx, 6)) { oProx = (PFN_PROX)detour(0x593580, (void *)hkProx, 6, -1); ok |= 2; }
    else if (p[0] == 0xe9) {                  /* ya lo engancho el coop: se llama al suyo despues */
        oProx = (PFN_PROX)(p + 5 + *(int *)(p + 1));
        VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(p + 1) = (DWORD)hkProx - (DWORD)(p + 5);
        VirtualProtect(p, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 5);
        ok |= 2;
    }
    logf_("zonas de mision %s/%s (basta un jugador: %s)", ok & 1 ? "ok" : "NO", ok & 2 ? "ok" : "NO", g_zoneAny ? "si" : "no");
}

static const struct { DWORD addr; int len; BYTE b[8]; } g_expect[] = {
    {0x4a0f00, 6, {0x64, 0xa1, 0, 0, 0, 0}},
    {0x4a20e5, 7, {0xa1, 0x14, 0xdb, 0x7a, 0, 0x33, 0xf6}},
    {0x4859c0, 5, {0xa1, 0x54, 0x34, 0x7a, 0}},
    {0x485200, 6, {0x81, 0xec, 0x20, 0x01, 0, 0}},
    {0x41f500, 5, {0xa1, 0xc4, 0x93, 0x77, 0}},
    {0x41ff40, 5, {0xa0, 0xb0, 0x94, 0x77, 0}},
    {0x487b90, 8, {0x51, 0x53, 0x56, 0xe8, 0x28, 0xf5, 0xff, 0xff}},
    {0x622b00, 6, {0x8a, 0x15, 0x00, 0x86, 0x81, 0}},
};
/* instrucciones que miran cuantos jugadores hay para elegir formato: posicion del operando */
static const struct { DWORD addr; int off; const char *what; } g_layout[] = {
    {0x4a1580, 1, "reparto de la pantalla"},
    {0x5021c8, 2, "proporcion de la mira"},   {0x5024c5, 2, "textura de la mira"},
    {0x5030de, 2, "textura de prismaticos"},  {0x503150, 1, "borde de la mira"},
    {0x504840, 2, "pulsaciones"},             {0x50489c, 2, "pulsaciones (posicion)"},
    {0x504e83, 2, "marcador"},                {0x504f5b, 2, "iconos del marcador"},
    {0x50c60a, 2, "minimapa y brujula"},
};

static BOOL CALLBACK enum_mon(HMONITOR m, HDC dc, LPRECT r, LPARAM l)
{
    MONITORINFO mi; RECT *out = (RECT *)l;
    static int seen;
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(m, &mi)) return TRUE;
    if (mi.dwFlags & MONITORINFOF_PRIMARY) out[0] = mi.rcMonitor;
    else if (++seen == (g_monIdx > 0 ? g_monIdx : 1)) out[1] = mi.rcMonitor;
    return TRUE;
}

static void write_default_ini(void)
{
    FILE *f = fopen(g_ini, "w");
    if (!f) return;
    fprintf(f,
        "; Sniper Elite - coop local en dos monitores (SniperElite.DosPantallas.asi)\n"
        "; Jugador 1 en el monitor principal de Windows, jugador 2 en el otro.\n\n"
        "[DosPantallas]\n"
        "Activado=1            ; 0 = el juego como siempre (pantalla dividida en un monitor)\n"
        "Intercambiar=0        ; 1 = jugador 1 en el monitor secundario y jugador 2 en el principal\n"
        "MonitorSecundario=1   ; con mas de dos monitores: cual de los no principales se usa (1, 2, ...)\n"
        "MenusEnAmbos=1        ; 1 = pausa y mapa se ven en los dos monitores, 0 = solo en el del jugador 1\n"
        "AtraparRaton=1        ; 1 = el raton no se sale del monitor del jugador 1 mientras juegas\n"
        "Log=1\n\n"
        "[Jugador2]\n"
        "Perfil=               ; nombre del perfil del jugador 2 (sensibilidad propia); vacio = el primero distinto al del jugador 1\n\n"
        "[Mision]\n"
        "ZonasConUno=0         ; 1 = las zonas que esperan a los dos jugadores se cumplen con uno (util si juegas solo)\n");
    fclose(f);
}

static void install(void)
{
    RECT mon[2];
    unsigned k;
    DWORD old;
    memset(mon, 0, sizeof mon);
    EnumDisplayMonitors(NULL, NULL, enum_mon, (LPARAM)mon);
    if (IsRectEmpty(&mon[0]) || IsRectEmpty(&mon[1])) { logf_("solo hay un monitor: no se cambia nada"); return; }
    g_rMain = mon[g_swap ? 1 : 0]; g_rSecond = mon[g_swap ? 0 : 1];
    logf_("jugador 1 en (%ld,%ld) %ldx%ld, jugador 2 en (%ld,%ld) %ldx%ld", g_rMain.left, g_rMain.top,
          g_rMain.right - g_rMain.left, g_rMain.bottom - g_rMain.top, g_rSecond.left, g_rSecond.top,
          g_rSecond.right - g_rSecond.left, g_rSecond.bottom - g_rSecond.top);

    /* se comprueba todo antes de tocar nada: o se instala entero o no se instala */
    for (k = 0; k < sizeof g_expect / sizeof *g_expect; k++)
        if (IsBadReadPtr((void *)g_expect[k].addr, 8) || memcmp((void *)g_expect[k].addr, g_expect[k].b, g_expect[k].len)) {
            logf_("ERROR: bytes inesperados en %08lx; no se cambia nada", g_expect[k].addr); return;
        }
    for (k = 0; k < sizeof g_layout / sizeof *g_layout; k++)
        if (*(DWORD *)(g_layout[k].addr + g_layout[k].off) != A_NLOCALS) {
            logf_("ERROR: %s (%08lx) no coincide; no se cambia nada", g_layout[k].what, g_layout[k].addr); return;
        }
    for (k = 0; k < sizeof g_layout / sizeof *g_layout; k++) {
        DWORD *p = (DWORD *)(g_layout[k].addr + g_layout[k].off);
        VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old);
        *p = (DWORD)&g_layoutN;
        VirtualProtect(p, 4, old, &old);
    }
    oMkLocals = (PFN_MKLOCALS)detour(0x4a0f00, (void *)hkMkLocals, 6, -1);
    oPresent = (PFN_VOID)detour(0x4859c0, (void *)hkPresent, 5, -1);
    oReset = (PFN_RESET)detour(0x487b90, (void *)hkReset, 8, 3);
    oVideoInit = (PFN_VOID)detour(0x622b00, (void *)hkVideoInit, 6, -1);
    oApplyView = (PFN_VOID)detour(0x485200, (void *)hkApplyView, 6, -1);
    oEffects = (PFN_VOID)detour(0x41f500, (void *)hkEffects, 5, -1);
    oScope = (PFN_VOID)detour(0x41ff40, (void *)hkScope, 5, -1);
    detour(0x4a20e5, (void *)stub_views, 7, -1);
    logf_("instalado");
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    char *p;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    g_inst = h;
    GetModuleFileNameA(h, g_dir, sizeof g_dir);
    if ((p = strrchr(g_dir, '\\'))) p[1] = 0;
    snprintf(g_ini, sizeof g_ini, "%sSniperElite.DosPantallas.ini", g_dir);
    snprintf(g_logPath, sizeof g_logPath, "%sSniperElite.DosPantallas.log", g_dir);
    if (GetFileAttributesA(g_ini) == INVALID_FILE_ATTRIBUTES) write_default_ini();
    g_log = GetPrivateProfileIntA("DosPantallas", "Log", 1, g_ini);
    g_menus = GetPrivateProfileIntA("DosPantallas", "MenusEnAmbos", 1, g_ini);
    g_swap = GetPrivateProfileIntA("DosPantallas", "Intercambiar", 0, g_ini);
    g_clip = GetPrivateProfileIntA("DosPantallas", "AtraparRaton", 1, g_ini);
    g_monIdx = GetPrivateProfileIntA("DosPantallas", "MonitorSecundario", 1, g_ini);
    GetPrivateProfileStringA("Jugador2", "Perfil", "", g_p2Profile, sizeof g_p2Profile, g_ini);
    if ((p = strchr(g_p2Profile, ';'))) *p = 0;
    for (p = g_p2Profile + strlen(g_p2Profile); p > g_p2Profile && (p[-1] == ' ' || p[-1] == '\t'); ) *--p = 0;
    g_zoneAny = GetPrivateProfileIntA("Mision", "ZonasConUno", 0, g_ini);
    if (g_log) DeleteFileA(g_logPath);
    logf_("SniperElite.DosPantallas v" VERSION);
    if (!GetPrivateProfileIntA("DosPantallas", "Activado", 1, g_ini)) { logf_("desactivado en el ini"); return TRUE; }
    g_t0 = GetTickCount();
    install();
    install_zones();
    return TRUE;
}
