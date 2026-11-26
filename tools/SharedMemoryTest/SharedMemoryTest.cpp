#include "HalSharedMemory.h"
#include <stdio.h>
#include <stdlib.h>
/////////////////////////////////////////////////////////////////////////////
int main(int argc, char* argv[])
{
	int nLoops = (argc > 1) ? atoi(argv[1]) : 3;

	if (nLoops < 1)
		nLoops = 1;

	for (int i = 0; i < nLoops; i++)
	{
		CRtssHalSharedReader reader;

		if (!reader.Open())
		{
			printf("[%d] OpenFileMapping failed. Is RtssHalOverlay.dll running?\n", i);
		}
		else
		{
			RTSS_HAL_SHARED_MEMORY s;

			if (!reader.Read(s))
			{
				printf("[%d] Read failed or data invalid.\n", i);
			}
			else
			{
				printf("[%d] sig=0x%08X ver=0x%08X seq=%u update=%u pid=%u count=%u qpc=%llu\n",
					i, s.dwSignature, s.dwVersion, s.dwSeq, s.dwUpdateTick,
					s.dwWriterProcessId, s.dwMetricCount, s.qwHostQpcNs);

				printf("     fps=%.2f frametime=%.3f ms\n", s.frame.fltFramerate, s.frame.fltFrametime);

				DWORD mask = s.quick.dwValidMask;

				if (mask & RTSS_HAL_QUICK_CPU_FREQ)		printf("     cpu.freq=%.1f MHz\n", s.quick.fltCpuFreqMhz);
				if (mask & RTSS_HAL_QUICK_CPU_LOAD)		printf("     cpu.load=%.2f %%\n", s.quick.fltCpuLoad);
				if (mask & RTSS_HAL_QUICK_CPU_TEMP)		printf("     cpu.temp=%.2f C\n", s.quick.fltCpuTemp);
				if (mask & RTSS_HAL_QUICK_GPU_LOAD)		printf("     gpu.load=%.2f %%\n", s.quick.fltGpuLoad);
				if (mask & RTSS_HAL_QUICK_GPU_TEMP)		printf("     gpu.temp=%.2f C\n", s.quick.fltGpuTemp);
				if (mask & RTSS_HAL_QUICK_GPU_POWER)	printf("     gpu.power=%.2f W\n", s.quick.fltGpuPower);
				if (mask & RTSS_HAL_QUICK_MEM_LOAD)		printf("     mem.load=%.2f %%\n", s.quick.fltMemLoad);
				if (mask & RTSS_HAL_QUICK_VRAM_LOAD)	printf("     gpu.mem.load=%.2f %%\n", s.quick.fltVramLoad);
				if (mask & RTSS_HAL_QUICK_PERFCAP)		printf("     gpu.perfcap=%.0f\n", s.quick.fltGpuPerfCapMask);
				if (mask & RTSS_HAL_QUICK_DISPLAY_REFRESH) printf("     display.refresh=%.2f Hz\n", s.quick.fltDisplayRefresh);

				DWORD nShow = s.dwMetricCount < 20 ? s.dwMetricCount : 20;

				for (DWORD j = 0; j < nShow; j++)
					printf("     [%02u] %-40s = %.3f %s\n", j, s.metrics[j].szName,
						s.metrics[j].fltValue, s.metrics[j].szUnits);
			}
		}

		if (i + 1 < nLoops)
			Sleep(1000);
	}

	return 0;
}
