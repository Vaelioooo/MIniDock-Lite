/* CPU / GPU temperature providers. Values are only ever read from a sensor, never estimated. */
#define COBJMACROS
#include <windows.h>
#include <wbemidl.h>
#include <oleauto.h>
#include <wchar.h>
#include "temperature.h"

/* ---------------------------------------------------------------- WMI helpers */
static BOOL WmiConnect(const WCHAR *ns, IWbemLocator **loc, IWbemServices **svc) {
    *loc = NULL; *svc = NULL;
    if (FAILED(CoCreateInstance(&CLSID_WbemLocator, NULL, CLSCTX_INPROC_SERVER, &IID_IWbemLocator, (void **)loc)) || !*loc) return FALSE;
    BSTR b = SysAllocString(ns);
    HRESULT hr = IWbemLocator_ConnectServer(*loc, b, NULL, NULL, NULL, 0, NULL, NULL, svc);
    SysFreeString(b);
    if (SUCCEEDED(hr) && *svc)
        hr = CoSetProxyBlanket((IUnknown *)*svc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL,
                               RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);
    if (FAILED(hr) || !*svc) {
        if (*svc) IWbemServices_Release(*svc);
        IWbemLocator_Release(*loc); *loc = NULL; *svc = NULL; return FALSE;
    }
    return TRUE;
}
static void WmiClose(IWbemLocator *loc, IWbemServices *svc) {
    if (svc) IWbemServices_Release(svc);
    if (loc) IWbemLocator_Release(loc);
}
static IEnumWbemClassObject *WmiQuery(IWbemServices *svc, const WCHAR *wql) {
    IEnumWbemClassObject *en = NULL;
    BSTR lang = SysAllocString(L"WQL"), q = SysAllocString(wql);
    HRESULT hr = IWbemServices_ExecQuery(svc, lang, q, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, NULL, &en);
    SysFreeString(lang); SysFreeString(q);
    return SUCCEEDED(hr) ? en : NULL;
}
static BOOL VarNum(const VARIANT *v, double *out) {
    switch (V_VT(v)) {
    case VT_I1: *out = V_I1(v); return TRUE;   case VT_UI1: *out = V_UI1(v); return TRUE;
    case VT_I2: *out = V_I2(v); return TRUE;   case VT_UI2: *out = V_UI2(v); return TRUE;
    case VT_I4: *out = V_I4(v); return TRUE;   case VT_UI4: *out = V_UI4(v); return TRUE;
    case VT_I8: *out = (double)V_I8(v); return TRUE;
    case VT_UI8: *out = (double)V_UI8(v); return TRUE;
    case VT_R4: *out = V_R4(v); return TRUE;   case VT_R8: *out = V_R8(v); return TRUE;
    case VT_BSTR: if (V_BSTR(v)) { *out = _wtof(V_BSTR(v)); return TRUE; } return FALSE;   /* uint64 properties arrive as strings */
    default: return FALSE;
    }
}
static int RoundC(double c) { return (int)(c + (c >= 0 ? 0.5 : -0.5)); }

/* Kelvin-based thermal zones: kind 0 = perf counter class (Kelvin), kind 1 = ACPI (tenths of a Kelvin) */
static int ThermalZones(const WCHAR *ns, const WCHAR *wql, const WCHAR *prop, double divisor) {
    IWbemLocator *loc; IWbemServices *svc; int best = -1;
    if (!WmiConnect(ns, &loc, &svc)) return -1;
    IEnumWbemClassObject *en = WmiQuery(svc, wql);
    if (en) {
        for (int i = 0; i < 8; i++) {
            IWbemClassObject *obj = NULL; ULONG got = 0;
            if (FAILED(IEnumWbemClassObject_Next(en, 300, 1, &obj, &got)) || !got || !obj) break;
            VARIANT v; VariantInit(&v); double raw = 0;
            if (SUCCEEDED(IWbemClassObject_Get(obj, prop, 0, &v, NULL, NULL)) && VarNum(&v, &raw)) {
                int c = RoundC(raw / divisor - 273.15);
                if (c >= 1 && c <= 115 && c > best) best = c;
            }
            VariantClear(&v); IWbemClassObject_Release(obj);
        }
        IEnumWbemClassObject_Release(en);
    }
    WmiClose(loc, svc);
    return best;
}
static int CpuThermalCounter(void) {   /* \Thermal Zone Information(*)\Temperature, readable without administrator rights */
    return ThermalZones(L"ROOT\\CIMV2", L"SELECT Temperature FROM Win32_PerfFormattedData_Counters_ThermalZoneInformation", L"Temperature", 1.0);
}
static int CpuAcpiZone(void) {
    return ThermalZones(L"ROOT\\WMI", L"SELECT CurrentTemperature FROM MSAcpi_ThermalZoneTemperature", L"CurrentTemperature", 10.0);
}

/* Public sensor providers that publish through WMI while their program is running. */
static void HwMonitor(const WCHAR *ns, int *cpu, int *gpu) {
    IWbemLocator *loc; IWbemServices *svc;
    if (!WmiConnect(ns, &loc, &svc)) return;
    IEnumWbemClassObject *en = WmiQuery(svc, L"SELECT Name,Value FROM Sensor WHERE SensorType='Temperature'");
    if (en) {
        for (int i = 0; i < 64; i++) {
            IWbemClassObject *obj = NULL; ULONG got = 0;
            if (FAILED(IEnumWbemClassObject_Next(en, 300, 1, &obj, &got)) || !got || !obj) break;
            VARIANT n, v; VariantInit(&n); VariantInit(&v); double val = 0;
            if (SUCCEEDED(IWbemClassObject_Get(obj, L"Name", 0, &n, NULL, NULL)) && V_VT(&n) == VT_BSTR && V_BSTR(&n) &&
                SUCCEEDED(IWbemClassObject_Get(obj, L"Value", 0, &v, NULL, NULL)) && VarNum(&v, &val)) {
                int c = RoundC(val);
                if (c >= 1 && c <= 130) {
                    if (wcsstr(V_BSTR(&n), L"GPU")) { if (c > *gpu) *gpu = c; }
                    else if (wcsstr(V_BSTR(&n), L"CPU") || wcsstr(V_BSTR(&n), L"Core") || wcsstr(V_BSTR(&n), L"Tctl") || wcsstr(V_BSTR(&n), L"Tdie")) { if (c > *cpu) *cpu = c; }
                }
            }
            VariantClear(&n); VariantClear(&v); IWbemClassObject_Release(obj);
        }
        IEnumWbemClassObject_Release(en);
    }
    WmiClose(loc, svc);
}
static int g_hwTick; static int g_hwCpu = -1, g_hwGpu = -1; static BOOL g_hwDone;
static void HwMonitorBoth(void) {   /* one WMI pass serves both the CPU and the GPU fallbacks */
    if (g_hwDone) return;
    g_hwDone = TRUE; g_hwCpu = g_hwGpu = -1; (void)g_hwTick;
    HwMonitor(L"ROOT\\LibreHardwareMonitor", &g_hwCpu, &g_hwGpu);
    if (g_hwCpu < 0 && g_hwGpu < 0) HwMonitor(L"ROOT\\OpenHardwareMonitor", &g_hwCpu, &g_hwGpu);
}
static int CpuHwMonitor(void) { HwMonitorBoth(); return g_hwCpu; }
static int GpuHwMonitor(void) { HwMonitorBoth(); return g_hwGpu; }

/* ---------------------------------------------------------------- GPU */
static int GpuNvml(void) {   /* NVIDIA's management library, shipped with the display driver */
    HMODULE h = LoadLibraryW(L"nvml.dll");
    if (!h) return -1;
    typedef int (__cdecl *InitFn)(void); typedef int (__cdecl *ShutFn)(void);
    typedef int (__cdecl *DevFn)(unsigned int, void **); typedef int (__cdecl *TempFn)(void *, unsigned int, unsigned int *);
    InitFn init = (InitFn)GetProcAddress(h, "nvmlInit_v2"); if (!init) init = (InitFn)GetProcAddress(h, "nvmlInit");
    ShutFn shut = (ShutFn)GetProcAddress(h, "nvmlShutdown");
    DevFn dev = (DevFn)GetProcAddress(h, "nvmlDeviceGetHandleByIndex_v2"); if (!dev) dev = (DevFn)GetProcAddress(h, "nvmlDeviceGetHandleByIndex");
    TempFn tmp = (TempFn)GetProcAddress(h, "nvmlDeviceGetTemperature");
    int best = -1;
    if (init && dev && tmp && init() == 0) {
        for (unsigned i = 0; i < 4; i++) {
            void *d = NULL; unsigned t = 0;
            if (dev(i, &d) != 0) break;
            if (tmp(d, 0 /* NVML_TEMPERATURE_GPU */, &t) == 0 && t >= 1 && t <= 130 && (int)t > best) best = (int)t;
        }
        if (shut) shut();
    }
    FreeLibrary(h);
    return best;
}

/* WDDM adapter performance data (D3DKMT): the kernel-mode driver reports temperature in tenths of a degree
   for any vendor that implements it. Layouts follow the WDK structures; unsupported drivers just fail the call. */
typedef struct { UINT hAdapter; LUID luid; ULONG sources; BOOL pmr; } KmtAdapter;
typedef struct { ULONG num; KmtAdapter *p; } KmtEnum2;
typedef struct { UINT hAdapter; int type; void *data; UINT size; } KmtQuery;
typedef struct { ULONG phys; ULONGLONG memFreq, maxMemFreq, maxMemFreqOC, memBw, pcieBw; ULONG fan, power, temp; UCHAR psOverride; } KmtPerf;
typedef struct { UINT hAdapter; } KmtClose;
static int GpuWddm(void) {
    HMODULE g = GetModuleHandleW(L"gdi32.dll"); if (!g) g = LoadLibraryW(L"gdi32.dll");
    if (!g) return -1;
    LONG (WINAPI *en2)(KmtEnum2 *) = (LONG (WINAPI *)(KmtEnum2 *))GetProcAddress(g, "D3DKMTEnumAdapters2");
    LONG (WINAPI *qry)(KmtQuery *) = (LONG (WINAPI *)(KmtQuery *))GetProcAddress(g, "D3DKMTQueryAdapterInfo");
    LONG (WINAPI *cls)(KmtClose *) = (LONG (WINAPI *)(KmtClose *))GetProcAddress(g, "D3DKMTCloseAdapter");
    if (!en2 || !qry || !cls) return -1;
    KmtEnum2 e; ZeroMemory(&e, sizeof e);
    if (en2(&e) < 0 || e.num == 0 || e.num > 16) return -1;
    KmtAdapter list[16]; ZeroMemory(list, sizeof list);
    e.p = list;
    if (en2(&e) < 0) return -1;
    int best = -1;
    for (ULONG i = 0; i < e.num && i < 16; i++) {
        KmtPerf pf; ZeroMemory(&pf, sizeof pf);
        KmtQuery q; q.hAdapter = list[i].hAdapter; q.type = 62 /* KMTQAITYPE_ADAPTERPERFDATA */; q.data = &pf; q.size = sizeof pf;
        if (qry(&q) >= 0) {
            int c = (int)(pf.temp / 10);
            if (c >= 1 && c <= 130 && c > best) best = c;
        }
        KmtClose cl; cl.hAdapter = list[i].hAdapter; cls(&cl);
    }
    return best;
}

/* ---------------------------------------------------------------- source selection */
typedef int (*TempFn)(void);
static int Probe(const TempFn *fn, int n, int *sel, DWORD *retry, BOOL *tried) {
    DWORD now = GetTickCount();
    if (*sel >= 0) { int v = fn[*sel](); if (v >= 0) return v; *sel = -1; }   /* the remembered source stopped answering */
    if (*tried && now - *retry < 300000) return -1;                           /* nothing worked: look again in 5 minutes */
    *tried = TRUE; *retry = now;
    for (int i = 0; i < n; i++) { int v = fn[i](); if (v >= 0) { *sel = i; return v; } }
    return -1;
}
BOOL MiniDockQueryTemps(MiniDockTemps *out) {
    static int cpuSel = -1, gpuSel = -1; static DWORD cpuRetry, gpuRetry; static BOOL cpuTried, gpuTried;
    static const TempFn cpuFn[] = { CpuThermalCounter, CpuAcpiZone, CpuHwMonitor };
    static const TempFn gpuFn[] = { GpuNvml, GpuWddm, GpuHwMonitor };
    if (!out) return FALSE;
    HRESULT ci = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    BOOL uninit = SUCCEEDED(ci);
    BOOL comOk = SUCCEEDED(ci) || ci == RPC_E_CHANGED_MODE;
    if (comOk) CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL);
    g_hwDone = FALSE;
    out->cpu_c = comOk ? Probe(cpuFn, 3, &cpuSel, &cpuRetry, &cpuTried) : -1;
    out->gpu_c = Probe(gpuFn, 3, &gpuSel, &gpuRetry, &gpuTried);
    if (uninit) CoUninitialize();
    return out->cpu_c >= 0 || out->gpu_c >= 0;
}
