#ifndef MINIDOCK_TEMPERATURE_H
#define MINIDOCK_TEMPERATURE_H
#include <windows.h>
typedef struct MiniDockTemps {
    int cpu_c; /* degrees C, -1 when no source reports a CPU temperature */
    int gpu_c; /* degrees C, -1 when no source reports a GPU temperature */
} MiniDockTemps;
/* Call on a worker thread: WMI, PDH-backed counters and vendor drivers may block.
   Sources, official first, then public interfaces:
     CPU: Windows thermal-zone performance counters -> ACPI thermal zone (root\WMI)
          -> LibreHardwareMonitor / OpenHardwareMonitor WMI provider when one is running
     GPU: NVIDIA NVML -> WDDM adapter performance data (D3DKMT, any vendor whose driver reports it)
          -> LibreHardwareMonitor / OpenHardwareMonitor WMI provider when one is running
   A source that works is remembered; sources that fail are only retried every few minutes. */
BOOL MiniDockQueryTemps(MiniDockTemps *out);
#endif
