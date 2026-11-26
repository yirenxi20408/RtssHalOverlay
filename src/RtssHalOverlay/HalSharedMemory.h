#ifndef _HAL_SHARED_MEMORY_INCLUDED_
#define _HAL_SHARED_MEMORY_INCLUDED_
/////////////////////////////////////////////////////////////////////////////
// Shared memory published by the customized OverlayEditor plugin.
//
// Mapping name : RTSSHalSharedMemory
// Mutex name   : RTSSHalSharedMemoryMutex
//
// Consumers may include this header directly, call CRtssHalSharedReader::Open()
// and then Read()/Data() to obtain a stable snapshot. The layout is plain C
// with fixed-size fields and 4-byte packing.
/////////////////////////////////////////////////////////////////////////////
#include <windows.h>
/////////////////////////////////////////////////////////////////////////////
#define RTSS_HAL_SHARED_MAPPING_NAME		"RTSSHalSharedMemory"
#define RTSS_HAL_SHARED_MUTEX_NAME			"RTSSHalSharedMemoryMutex"
#define RTSS_HAL_SHARED_SIGNATURE			'SHAL'
#define RTSS_HAL_SHARED_VERSION				0x00010001

#define RTSS_HAL_MAX_METRICS				256
#define RTSS_HAL_MAX_NAME					128
#define RTSS_HAL_MAX_UNITS					32
#define RTSS_HAL_MAX_GROUP					64
#define RTSS_HAL_MAX_PATH					260
/////////////////////////////////////////////////////////////////////////////
#define RTSS_HAL_MEMORY_FLAG_VALID			0x00000001

#define RTSS_HAL_METRIC_FLAG_VALID			0x00000001
#define RTSS_HAL_METRIC_FLAG_DIRTY			0x00000002
/////////////////////////////////////////////////////////////////////////////
#define RTSS_HAL_QUICK_FPS					0x00000001
#define RTSS_HAL_QUICK_FRMTIME				0x00000002
#define RTSS_HAL_QUICK_CPU_FREQ				0x00000004
#define RTSS_HAL_QUICK_CPU_LOAD				0x00000008
#define RTSS_HAL_QUICK_CPU_TEMP				0x00000010
#define RTSS_HAL_QUICK_GPU_LOAD				0x00000020
#define RTSS_HAL_QUICK_GPU_TEMP				0x00000040
#define RTSS_HAL_QUICK_GPU_POWER			0x00000080
#define RTSS_HAL_QUICK_MEM_LOAD				0x00000100
#define RTSS_HAL_QUICK_VRAM_LOAD			0x00000200
#define RTSS_HAL_QUICK_PERFCAP				0x00000400
#define RTSS_HAL_QUICK_DISPLAY_REFRESH		0x00000800
/////////////////////////////////////////////////////////////////////////////
#pragma pack(push, 4)

typedef struct tagRTSS_HAL_SHARED_METRIC
{
	char		szName[RTSS_HAL_MAX_NAME];
	char		szUnits[RTSS_HAL_MAX_UNITS];
	char		szGroup[RTSS_HAL_MAX_GROUP];
	DWORD		dwId;
	float		fltValue;
	float		fltPollingTime;
	DWORD		dwFlags;
	DWORD		dwReserved;
} RTSS_HAL_SHARED_METRIC, *LPRTSS_HAL_SHARED_METRIC;

typedef struct tagRTSS_HAL_SHARED_FRAME
{
	DWORD		dwProcessId;
	char		szProcessName[RTSS_HAL_MAX_PATH];
	float		fltFramerate;
	float		fltFrametime;
	float		fltFramerateMin;
	float		fltFramerateAvg;
	float		fltFramerateMax;
	float		fltFramerate1Dot0PercentLow;
	float		fltFramerate0Dot1PercentLow;
	ULONGLONG	qwTimestamp;
	DWORD		dwFlags;
	DWORD		dwReserved;
} RTSS_HAL_SHARED_FRAME, *LPRTSS_HAL_SHARED_FRAME;

typedef struct tagRTSS_HAL_SHARED_QUICK
{
	float		fltFps;
	float		fltFrametime;
	float		fltCpuFreqMhz;
	float		fltCpuLoad;
	float		fltCpuTemp;
	float		fltGpuLoad;
	float		fltGpuTemp;
	float		fltGpuPower;
	float		fltMemLoad;
	float		fltVramLoad;
	float		fltGpuPerfCapMask;
	float		fltDisplayRefresh;
	DWORD		dwValidMask;
	DWORD		dwReserved;
} RTSS_HAL_SHARED_QUICK, *LPRTSS_HAL_SHARED_QUICK;

typedef struct tagRTSS_HAL_SHARED_MEMORY
{
	DWORD		dwSignature;
	DWORD		dwVersion;
	DWORD		dwStructSize;
	DWORD		dwFlags;
	DWORD		dwSeq;				// seqlock. 奇数 = writing, 偶数 = stable. Writer: +1 before, +1 after.
	DWORD		dwSequence;
	DWORD		dwUpdateTick;
	DWORD		dwWriterProcessId;
	DWORD		dwMetricCount;
	DWORD		dwMetricCapacity;
	DWORD		dwReserved0;
	DWORD		dwReserved1;
	ULONGLONG	qwHostQpcNs;

	RTSS_HAL_SHARED_FRAME	frame;
	RTSS_HAL_SHARED_QUICK	quick;
	RTSS_HAL_SHARED_METRIC	metrics[RTSS_HAL_MAX_METRICS];
} RTSS_HAL_SHARED_MEMORY, *LPRTSS_HAL_SHARED_MEMORY;

#pragma pack(pop)
/////////////////////////////////////////////////////////////////////////////
// Read-only helper for external consumers.
/////////////////////////////////////////////////////////////////////////////
class CRtssHalSharedReader
{
public:
	CRtssHalSharedReader() : m_hMapFile(NULL), m_hMutex(NULL), m_pMem(NULL) {}
	~CRtssHalSharedReader() { Close(); }

	BOOL Open()
	{
		Close();

		HANDLE hMapFile = OpenFileMapping(FILE_MAP_READ, FALSE, RTSS_HAL_SHARED_MAPPING_NAME);

		if (!hMapFile)
			return FALSE;

		LPCVOID pMem = MapViewOfFile(hMapFile, FILE_MAP_READ, 0, 0, 0);

		if (!pMem)
		{
			CloseHandle(hMapFile);
			return FALSE;
		}

		LPRTSS_HAL_SHARED_MEMORY pHeader = (LPRTSS_HAL_SHARED_MEMORY)pMem;

		if ((pHeader->dwSignature != RTSS_HAL_SHARED_SIGNATURE) ||
			(pHeader->dwVersion != RTSS_HAL_SHARED_VERSION) ||
			(pHeader->dwStructSize != sizeof(RTSS_HAL_SHARED_MEMORY)) ||
			!(pHeader->dwFlags & RTSS_HAL_MEMORY_FLAG_VALID))
		{
			UnmapViewOfFile(pMem);
			CloseHandle(hMapFile);
			return FALSE;
		}

		m_hMapFile = hMapFile;
		m_pMem = pMem;
		m_hMutex = OpenMutex(SYNCHRONIZE, FALSE, RTSS_HAL_SHARED_MUTEX_NAME);

		return TRUE;
	}

	void Close()
	{
		if (m_pMem)
		{
			UnmapViewOfFile(m_pMem);
			m_pMem = NULL;
		}

		if (m_hMutex)
		{
			CloseHandle(m_hMutex);
			m_hMutex = NULL;
		}

		if (m_hMapFile)
		{
			CloseHandle(m_hMapFile);
			m_hMapFile = NULL;
		}
	}

	BOOL IsOpen() const { return m_pMem != NULL; }
	const RTSS_HAL_SHARED_MEMORY* Data() const { return (const RTSS_HAL_SHARED_MEMORY*)m_pMem; }

	BOOL Read(RTSS_HAL_SHARED_MEMORY& out)
	{
		if (!m_pMem)
			return FALSE;

		LPRTSS_HAL_SHARED_MEMORY pHeader = (LPRTSS_HAL_SHARED_MEMORY)m_pMem;

		for (DWORD dwRetry = 0; dwRetry < 100; dwRetry++)
		{
			DWORD dwSeq1 = pHeader->dwSeq;

			if (dwSeq1 & 1)
			{
				Sleep(0);
				continue;
			}

			CopyMemory(&out, m_pMem, sizeof(out));

			DWORD dwSeq2 = pHeader->dwSeq;

			if ((dwSeq1 == dwSeq2) && !(dwSeq2 & 1))
				break;

			if (dwRetry == 99)
			{
				BOOL bLocked = m_hMutex && (WaitForSingleObject(m_hMutex, 100) == WAIT_OBJECT_0);

				CopyMemory(&out, m_pMem, sizeof(out));

				if (bLocked)
					ReleaseMutex(m_hMutex);
			}
		}

		return (out.dwSignature == RTSS_HAL_SHARED_SIGNATURE) &&
			(out.dwVersion == RTSS_HAL_SHARED_VERSION) &&
			(out.dwStructSize == sizeof(out)) &&
			(out.dwFlags & RTSS_HAL_MEMORY_FLAG_VALID);
	}

private:
	HANDLE	m_hMapFile;
	HANDLE	m_hMutex;
	LPCVOID	m_pMem;
};
/////////////////////////////////////////////////////////////////////////////
// Writer used inside the customized OverlayEditor.dll.
/////////////////////////////////////////////////////////////////////////////
class CHalSharedMemoryExporter
{
public:
	CHalSharedMemoryExporter();
	~CHalSharedMemoryExporter();

	BOOL Create();
	void Close();
	void Update();

	void Configure(BOOL bSharedMemoryEnabled, BOOL bJsonEnabled, LPCSTR lpJsonPath, DWORD dwJsonIntervalMs);

	BOOL IsCreated() const { return m_pMem != NULL; }

private:
	void FillQuick(const RTSS_HAL_SHARED_METRIC* lpMetrics, DWORD dwCount, RTSS_HAL_SHARED_QUICK& quick);
	void WriteJson(const RTSS_HAL_SHARED_FRAME& frame, const RTSS_HAL_SHARED_QUICK& quick, const RTSS_HAL_SHARED_METRIC* lpMetrics, DWORD dwCount);

	HANDLE					m_hMapFile;
	HANDLE					m_hMutex;
	LPRTSS_HAL_SHARED_MEMORY	m_pMem;
	RTSS_HAL_SHARED_METRIC*	m_pMetrics;
	DWORD					m_dwSequence;

	BOOL					m_bSharedMemoryEnabled;
	BOOL					m_bJsonEnabled;
	char					m_szJsonPath[MAX_PATH];
	DWORD					m_dwJsonIntervalMs;
	DWORD					m_dwLastJsonTick;
};
/////////////////////////////////////////////////////////////////////////////
#endif
