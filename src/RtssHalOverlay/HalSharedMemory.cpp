// HalSharedMemory.cpp : publishes RTSS HAL data sources and frame statistics
// through a named file mapping.
/////////////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "OverlayEditor.h"
#include "HalSharedMemory.h"
#include "RTSSSharedMemory.h"

#include <float.h>
#include <stdio.h>
#include <string>

static HANDLE s_hRTSSMapFile = NULL;
static LPVOID s_pRTSSMapView = NULL;

static BOOL IsFiniteMetricValue(float fltValue)
{
	return _finite(fltValue) && (fltValue <= FLT_MAX / 2) && (fltValue >= -FLT_MAX / 2);
}

static BOOL IsMetricValueUsable(const RTSS_HAL_SHARED_METRIC& metric)
{
	if (!IsFiniteMetricValue(metric.fltValue))
		return FALSE;

	BOOL bTemperature =
		!strcmp(metric.szUnits, "\xC2\xB0\x43") ||
		!strcmp(metric.szUnits, "\xB0\x43") ||
		(strstr(metric.szName, "temperature") != NULL);

	if (bTemperature && (metric.fltValue >= 255.0f))
		return FALSE;

	return TRUE;
}

static void InvalidateCachedRTSSMapping()
{
	if (s_pRTSSMapView)
	{
		UnmapViewOfFile(s_pRTSSMapView);
		s_pRTSSMapView = NULL;
	}

	if (s_hRTSSMapFile)
	{
		CloseHandle(s_hRTSSMapFile);
		s_hRTSSMapFile = NULL;
	}
}

static LPVOID GetCachedRTSSMapping()
{
	if (s_pRTSSMapView)
	{
		LPRTSS_SHARED_MEMORY lpCached = (LPRTSS_SHARED_MEMORY)s_pRTSSMapView;

		if ((lpCached->dwSignature == 'RTSS') && (lpCached->dwVersion >= 0x00020000))
			return s_pRTSSMapView;

		InvalidateCachedRTSSMapping();
	}

	HANDLE hMapFile = OpenFileMapping(FILE_MAP_ALL_ACCESS, FALSE, "RTSSSharedMemoryV2");

	if (!hMapFile)
		return NULL;

	LPVOID lpMapAddr = MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, 0);

	if (!lpMapAddr)
	{
		CloseHandle(hMapFile);
		return NULL;
	}

	LPRTSS_SHARED_MEMORY lpMem = (LPRTSS_SHARED_MEMORY)lpMapAddr;

	if ((lpMem->dwSignature != 'RTSS') || (lpMem->dwVersion < 0x00020000))
	{
		UnmapViewOfFile(lpMapAddr);
		CloseHandle(hMapFile);
		return NULL;
	}

	s_hRTSSMapFile = hMapFile;
	s_pRTSSMapView = lpMapAddr;

	return s_pRTSSMapView;
}
/////////////////////////////////////////////////////////////////////////////
static void AppendJsonString(std::string& str, LPCSTR lpStr)
{
	str += '"';

	for (LPCSTR lp = lpStr; lp && *lp; lp++)
	{
		switch (*lp)
		{
		case '\\':	str += "\\\\";	break;
		case '"':	str += "\\\"";	break;
		case '\r':	str += "\\r";	break;
		case '\n':	str += "\\n";	break;
		case '\t':	str += "\\t";	break;
		default:
			if ((BYTE)*lp < 0x20)
			{
				char szEsc[8];
				sprintf_s(szEsc, sizeof(szEsc), "\\u%04X", (BYTE)*lp);
				str += szEsc;
			}
			else
				str += *lp;
			break;
		}
	}

	str += '"';
}
/////////////////////////////////////////////////////////////////////////////
static void AppendJsonFloat(std::string& str, float fltValue)
{
	if (!IsFiniteMetricValue(fltValue))
	{
		str += "null";
		return;
	}

	char szValue[64];
	sprintf_s(szValue, sizeof(szValue), "%.3f", fltValue);
	str += szValue;
}
/////////////////////////////////////////////////////////////////////////////
static ULONGLONG GetQpcTimestampNs()
{
	LARGE_INTEGER liFreq;
	LARGE_INTEGER liCounter;

	if (!QueryPerformanceFrequency(&liFreq) || !liFreq.QuadPart || !QueryPerformanceCounter(&liCounter))
		return 0;

	ULONGLONG qwSeconds = (ULONGLONG)(liCounter.QuadPart / liFreq.QuadPart);
	ULONGLONG qwRemainder = (ULONGLONG)(liCounter.QuadPart % liFreq.QuadPart);

	return qwSeconds * 1000000000ULL + (qwRemainder * 1000000000ULL) / (ULONGLONG)liFreq.QuadPart;
}
/////////////////////////////////////////////////////////////////////////////
static RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY GetRTSSAppEntry(LPRTSS_SHARED_MEMORY lpMem, DWORD dwIndex)
{
	if (!lpMem || (dwIndex >= lpMem->dwAppArrSize))
		return NULL;

	if (lpMem->dwAppEntrySize < sizeof(RTSS_SHARED_MEMORY::RTSS_SHARED_MEMORY_APP_ENTRY))
		return NULL;

	return (RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY)
		((LPBYTE)lpMem + lpMem->dwAppArrOffset + dwIndex * lpMem->dwAppEntrySize);
}

static BOOL IsRTSSAppEntryActive(RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY lpEntry)
{
	if (!lpEntry || !lpEntry->dwProcessID || !lpEntry->dwTime1)
		return FALSE;

	return (GetTickCount() - lpEntry->dwTime1) <= 2000;
}

static RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY SelectRTSSAppEntry(LPRTSS_SHARED_MEMORY lpMem)
{
	if (!lpMem || (lpMem->dwSignature != 'RTSS') || (lpMem->dwVersion < 0x00020000))
		return NULL;

	RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY lpForeground = GetRTSSAppEntry(lpMem, lpMem->dwLastForegroundApp);

	if (IsRTSSAppEntryActive(lpForeground))
		return lpForeground;

	RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY lpBest = NULL;
	DWORD dwBestTime = 0;

	for (DWORD i = 0; i < lpMem->dwAppArrSize; i++)
	{
		RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY lpEntry = GetRTSSAppEntry(lpMem, i);

		if (IsRTSSAppEntryActive(lpEntry) && (!lpBest || (lpEntry->dwTime1 >= dwBestTime)))
		{
			lpBest = lpEntry;
			dwBestTime = lpEntry->dwTime1;
		}
	}

	return lpBest;
}

static void FillFrameStats(RTSS_HAL_SHARED_FRAME* lpFrame, LPRTSS_SHARED_MEMORY lpMem, RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY lpEntry)
{
	DWORD dwNow = GetTickCount();

	lpFrame->dwProcessId = lpEntry->dwProcessID;
	lstrcpynA(lpFrame->szProcessName, lpEntry->szName, RTSS_HAL_MAX_PATH);

	if (lpEntry->dwFrameTime)
		lpFrame->fltFrametime = lpEntry->dwFrameTime / 1000.0f;

	if (lpEntry->dwTime1 && ((dwNow - lpEntry->dwTime1) <= 2000))
		lpFrame->fltFramerate = lpEntry->dwStatFrameTimeBufFramerate / 10.0f;

	if (lpEntry->dwStatCount)
	{
		lpFrame->fltFramerateMin = lpEntry->dwStatFramerateMin / 10.0f;
		lpFrame->fltFramerateAvg = lpEntry->dwStatFramerateAvg / 10.0f;
		lpFrame->fltFramerateMax = lpEntry->dwStatFramerateMax / 10.0f;
	}

	if (lpMem->dwVersion >= 0x00020006)
	{
		lpFrame->fltFramerate1Dot0PercentLow = lpEntry->dwStatFramerate1Dot0PercentLow / 10.0f;
		lpFrame->fltFramerate0Dot1PercentLow = lpEntry->dwStatFramerate0Dot1PercentLow / 10.0f;
	}

	lpFrame->qwTimestamp = GetTickCount64();
	lpFrame->dwFlags = RTSS_HAL_METRIC_FLAG_VALID;
}

static void ReadRTSSFrameStats(RTSS_HAL_SHARED_FRAME* lpFrame)
{
	ZeroMemory(lpFrame, sizeof(RTSS_HAL_SHARED_FRAME));

	LPVOID lpMapAddr = GetCachedRTSSMapping();

	if (!lpMapAddr)
		return;

	LPRTSS_SHARED_MEMORY lpMem = (LPRTSS_SHARED_MEMORY)lpMapAddr;
	RTSS_SHARED_MEMORY::LPRTSS_SHARED_MEMORY_APP_ENTRY lpEntry = SelectRTSSAppEntry(lpMem);

	if (lpEntry)
		FillFrameStats(lpFrame, lpMem, lpEntry);
}
/////////////////////////////////////////////////////////////////////////////
CHalSharedMemoryExporter::CHalSharedMemoryExporter() :
	m_hMapFile(NULL),
	m_hMutex(NULL),
	m_pMem(NULL),
	m_pMetrics(NULL),
	m_dwSequence(0),
	m_bSharedMemoryEnabled(TRUE),
	m_bJsonEnabled(FALSE),
	m_dwJsonIntervalMs(1000),
	m_dwLastJsonTick(0)
{
	m_szJsonPath[0] = '\0';
}
/////////////////////////////////////////////////////////////////////////////
CHalSharedMemoryExporter::~CHalSharedMemoryExporter()
{
	Close();
}
/////////////////////////////////////////////////////////////////////////////
void CHalSharedMemoryExporter::Configure(BOOL bSharedMemoryEnabled, BOOL bJsonEnabled, LPCSTR lpJsonPath, DWORD dwJsonIntervalMs)
{
	m_bSharedMemoryEnabled = bSharedMemoryEnabled;
	m_bJsonEnabled = bJsonEnabled;
	m_dwJsonIntervalMs = dwJsonIntervalMs ? dwJsonIntervalMs : 1000;
	m_dwLastJsonTick = 0;

	if (lpJsonPath && *lpJsonPath)
		lstrcpynA(m_szJsonPath, lpJsonPath, MAX_PATH);
	else
		m_szJsonPath[0] = '\0';
}
/////////////////////////////////////////////////////////////////////////////
void CHalSharedMemoryExporter::FillQuick(const RTSS_HAL_SHARED_METRIC* lpMetrics, DWORD dwCount, RTSS_HAL_SHARED_QUICK& quick)
{
	ZeroMemory(&quick, sizeof(quick));

	for (DWORD i = 0; i < dwCount; i++)
	{
		const RTSS_HAL_SHARED_METRIC& metric = lpMetrics[i];

		if (!(metric.dwFlags & RTSS_HAL_METRIC_FLAG_VALID))
			continue;

		LPCSTR lpName = metric.szName;
		float fltValue = metric.fltValue;

		if (!IsFiniteMetricValue(fltValue))
			continue;

		if (!strcmp(lpName, "GPU1 PerfCap mask"))
		{
			quick.fltGpuPerfCapMask = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_PERFCAP;
		}
		else if (!strcmp(lpName, "Display1 refresh rate"))
		{
			quick.fltDisplayRefresh = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_DISPLAY_REFRESH;
		}
		else if (!strcmp(lpName, "GPU1 memory usage percent"))
		{
			quick.fltVramLoad = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_VRAM_LOAD;
		}
		else if (!strcmp(lpName, "GPU1 usage"))
		{
			quick.fltGpuLoad = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_GPU_LOAD;
		}
		else if (!strcmp(lpName, "GPU1 temperature"))
		{
			quick.fltGpuTemp = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_GPU_TEMP;
		}
		else if (!strcmp(lpName, "GPU1 power"))
		{
			quick.fltGpuPower = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_GPU_POWER;
		}
		else if (!strcmp(lpName, "RAM usage percent"))
		{
			quick.fltMemLoad = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_MEM_LOAD;
		}
		else if (!strcmp(lpName, "CPU clock"))
		{
			quick.fltCpuFreqMhz = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_CPU_FREQ;
		}
		else if (!strcmp(lpName, "CPU usage"))
		{
			quick.fltCpuLoad = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_CPU_LOAD;
		}
		else if (!strcmp(lpName, "CPU temperature"))
		{
			quick.fltCpuTemp = fltValue;
			quick.dwValidMask |= RTSS_HAL_QUICK_CPU_TEMP;
		}
	}
}
/////////////////////////////////////////////////////////////////////////////
void CHalSharedMemoryExporter::WriteJson(const RTSS_HAL_SHARED_FRAME& frame, const RTSS_HAL_SHARED_QUICK& quick, const RTSS_HAL_SHARED_METRIC* lpMetrics, DWORD dwCount)
{
	if (!m_bJsonEnabled)
		return;

	DWORD dwTick = GetTickCount();

	if (m_dwLastJsonTick && ((dwTick - m_dwLastJsonTick) < m_dwJsonIntervalMs))
		return;

	m_dwLastJsonTick = dwTick;

	char szPath[MAX_PATH];

	if (m_szJsonPath[0])
	{
		lstrcpynA(szPath, m_szJsonPath, MAX_PATH);
	}
	else
	{
		char szLocalAppData[MAX_PATH] = { 0 };

		if (!GetEnvironmentVariableA("LOCALAPPDATA", szLocalAppData, MAX_PATH))
			return;

		CString strDir;
		strDir.Format("%s\\LibrePanel", szLocalAppData);

		CreateDirectoryA(strDir, NULL);
		sprintf_s(szPath, sizeof(szPath), "%s\\hal.json", (LPCSTR)strDir);
	}

	std::string json;
	json.reserve(16384);

	json += "{\n";
	json += "  \"fps\": ";					AppendJsonFloat(json, frame.fltFramerate);	json += ",\n";
	json += "  \"frametime\": ";				AppendJsonFloat(json, frame.fltFrametime);	json += ",\n";
	json += "  \"fps_min\": ";				AppendJsonFloat(json, frame.fltFramerateMin);	json += ",\n";
	json += "  \"fps_avg\": ";				AppendJsonFloat(json, frame.fltFramerateAvg);	json += ",\n";
	json += "  \"fps_max\": ";				AppendJsonFloat(json, frame.fltFramerateMax);	json += ",\n";
	json += "  \"fps_1low\": ";				AppendJsonFloat(json, frame.fltFramerate1Dot0PercentLow);	json += ",\n";
	json += "  \"fps_0dot1low\": ";			AppendJsonFloat(json, frame.fltFramerate0Dot1PercentLow);	json += ",\n";

	DWORD dwQuickMask = quick.dwValidMask;

	if (dwQuickMask & RTSS_HAL_QUICK_CPU_FREQ)			{ json += "  \"cpu_freq_mhz\": ";		AppendJsonFloat(json, quick.fltCpuFreqMhz);		json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_CPU_LOAD)			{ json += "  \"cpu_load\": ";			AppendJsonFloat(json, quick.fltCpuLoad);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_CPU_TEMP)			{ json += "  \"cpu_temp\": ";			AppendJsonFloat(json, quick.fltCpuTemp);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_GPU_LOAD)			{ json += "  \"gpu_load\": ";			AppendJsonFloat(json, quick.fltGpuLoad);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_GPU_TEMP)			{ json += "  \"gpu_temp\": ";			AppendJsonFloat(json, quick.fltGpuTemp);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_GPU_POWER)			{ json += "  \"gpu_power\": ";			AppendJsonFloat(json, quick.fltGpuPower);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_MEM_LOAD)			{ json += "  \"mem_load\": ";			AppendJsonFloat(json, quick.fltMemLoad);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_VRAM_LOAD)			{ json += "  \"vram_load\": ";			AppendJsonFloat(json, quick.fltVramLoad);			json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_PERFCAP)			{ json += "  \"gpu_perfcap\": ";		AppendJsonFloat(json, quick.fltGpuPerfCapMask);	json += ",\n"; }
	if (dwQuickMask & RTSS_HAL_QUICK_DISPLAY_REFRESH)	{ json += "  \"display_refresh\": ";	AppendJsonFloat(json, quick.fltDisplayRefresh);	json += ",\n"; }

	json += "  \"metrics\": {\n";

	DWORD dwWritten = 0;

	for (DWORD i = 0; i < dwCount && dwWritten < RTSS_HAL_MAX_METRICS; i++)
	{
		const RTSS_HAL_SHARED_METRIC& metric = lpMetrics[i];

		if (!(metric.dwFlags & RTSS_HAL_METRIC_FLAG_VALID))
			continue;

		if (dwWritten)
			json += ",\n";

		json += "    ";
		AppendJsonString(json, metric.szName);
		json += ": ";
		AppendJsonFloat(json, metric.fltValue);

		dwWritten++;
	}

	json += "\n  }\n}\n";

	char szTmp[MAX_PATH];
	sprintf_s(szTmp, sizeof(szTmp), "%s.tmp", szPath);

	HANDLE hFile = CreateFileA(szTmp, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if (hFile == INVALID_HANDLE_VALUE)
		return;

	DWORD dwWrittenBytes = 0;
	WriteFile(hFile, json.c_str(), (DWORD)json.size(), &dwWrittenBytes, NULL);
	FlushFileBuffers(hFile);
	CloseHandle(hFile);

	MoveFileExA(szTmp, szPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
/////////////////////////////////////////////////////////////////////////////
BOOL CHalSharedMemoryExporter::Create()
{
	if (!m_bSharedMemoryEnabled)
		return FALSE;

	if (m_pMem)
		return TRUE;

	m_hMapFile = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
		0, sizeof(RTSS_HAL_SHARED_MEMORY), RTSS_HAL_SHARED_MAPPING_NAME);

	if (!m_hMapFile)
		return FALSE;

	m_hMutex = CreateMutex(NULL, FALSE, RTSS_HAL_SHARED_MUTEX_NAME);
	m_pMetrics = new RTSS_HAL_SHARED_METRIC[RTSS_HAL_MAX_METRICS];
	m_pMem = (LPRTSS_HAL_SHARED_MEMORY)MapViewOfFile(m_hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, 0);

	if (!m_hMutex || !m_pMetrics || !m_pMem)
	{
		Close();
		return FALSE;
	}

	if (WaitForSingleObject(m_hMutex, 100) == WAIT_OBJECT_0)
	{
		ZeroMemory(m_pMem, sizeof(RTSS_HAL_SHARED_MEMORY));

		m_pMem->dwSignature = RTSS_HAL_SHARED_SIGNATURE;
		m_pMem->dwVersion = RTSS_HAL_SHARED_VERSION;
		m_pMem->dwStructSize = sizeof(RTSS_HAL_SHARED_MEMORY);
		m_pMem->dwFlags = RTSS_HAL_MEMORY_FLAG_VALID;
		m_pMem->dwMetricCapacity = RTSS_HAL_MAX_METRICS;
		m_pMem->qwHostQpcNs = GetQpcTimestampNs();

		ReleaseMutex(m_hMutex);
	}

	return TRUE;
}
/////////////////////////////////////////////////////////////////////////////
void CHalSharedMemoryExporter::Close()
{
	InvalidateCachedRTSSMapping();

	if (m_pMem)
	{
		InterlockedIncrement((volatile LONG*)&m_pMem->dwSeq);

		m_pMem->dwFlags &= ~RTSS_HAL_MEMORY_FLAG_VALID;
		m_pMem->dwMetricCount = 0;
		m_pMem->qwHostQpcNs = 0;
		ZeroMemory(&m_pMem->frame, sizeof(m_pMem->frame));
		ZeroMemory(&m_pMem->quick, sizeof(m_pMem->quick));
		ZeroMemory(m_pMem->metrics, sizeof(m_pMem->metrics));

		InterlockedIncrement((volatile LONG*)&m_pMem->dwSeq);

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

	if (m_pMetrics)
	{
		delete [] m_pMetrics;
		m_pMetrics = NULL;
	}
}
/////////////////////////////////////////////////////////////////////////////
void CHalSharedMemoryExporter::Update()
{
	if (!Create())
		return;

	RTSS_HAL_SHARED_FRAME frame;

	ReadRTSSFrameStats(&frame);

	DWORD dwCount = 0;

	CHALDataSourcesList* lpSources = g_hal.GetDataSourcesList();

	if (lpSources)
	{
		// HAL only polls dirty sources. The overlay marks only sources used by the .ovl,
		// so the exporter must mark all HAL sources dirty before collecting all metrics.
		POSITION posDirty = lpSources->GetHeadPosition();

		while (posDirty)
		{
			CHALDataSource* lpDirty = lpSources->GetNext(posDirty);

			if (lpDirty)
				lpDirty->SetDirty(TRUE);
		}

		g_hal.UpdateSourcesAsync();

		POSITION pos = lpSources->GetHeadPosition();

		while (pos && (dwCount < RTSS_HAL_MAX_METRICS))
		{
			CHALDataSource* lpSource = lpSources->GetNext(pos);

			if (!lpSource)
				continue;

			RTSS_HAL_SHARED_METRIC* lpMetric = &m_pMetrics[dwCount];

			ZeroMemory(lpMetric, sizeof(RTSS_HAL_SHARED_METRIC));

			lstrcpynA(lpMetric->szName, (LPCSTR)lpSource->GetName(), RTSS_HAL_MAX_NAME);
			lstrcpynA(lpMetric->szUnits, (LPCSTR)lpSource->GetUnits(), RTSS_HAL_MAX_UNITS);
			lstrcpynA(lpMetric->szGroup, (LPCSTR)lpSource->GetGroup(), RTSS_HAL_MAX_GROUP);

			lpMetric->dwId = lpSource->GetID();
			lpMetric->fltValue = lpSource->GetData();
			lpMetric->fltPollingTime = lpSource->GetPollingTime();

			if (IsMetricValueUsable(*lpMetric))
			{
				lpMetric->dwFlags = RTSS_HAL_METRIC_FLAG_VALID;
			}
			else
			{
				lpMetric->fltValue = FLT_MAX;
				lpMetric->dwFlags = 0;
			}

			dwCount++;
		}
	}

	RTSS_HAL_SHARED_QUICK quick;

	FillQuick(m_pMetrics, dwCount, quick);

	quick.fltFps = frame.fltFramerate;

	if (frame.dwFlags & RTSS_HAL_METRIC_FLAG_VALID)
		quick.dwValidMask |= RTSS_HAL_QUICK_FPS;

	quick.fltFrametime = frame.fltFrametime;

	if (frame.fltFrametime > 0)
		quick.dwValidMask |= RTSS_HAL_QUICK_FRMTIME;

	if (WaitForSingleObject(m_hMutex, 100) == WAIT_OBJECT_0)
	{
		InterlockedIncrement((volatile LONG*)&m_pMem->dwSeq);

		m_pMem->dwSignature = RTSS_HAL_SHARED_SIGNATURE;
		m_pMem->dwVersion = RTSS_HAL_SHARED_VERSION;
		m_pMem->dwStructSize = sizeof(RTSS_HAL_SHARED_MEMORY);
		m_pMem->dwFlags = RTSS_HAL_MEMORY_FLAG_VALID;
		m_pMem->dwSequence++;
		m_pMem->dwUpdateTick = GetTickCount();
		m_pMem->dwWriterProcessId = GetCurrentProcessId();
		m_pMem->dwMetricCount = dwCount;
		m_pMem->dwMetricCapacity = RTSS_HAL_MAX_METRICS;
		m_pMem->qwHostQpcNs = GetQpcTimestampNs();
		m_pMem->frame = frame;
		m_pMem->quick = quick;

		if (dwCount)
			CopyMemory(m_pMem->metrics, m_pMetrics, dwCount * sizeof(RTSS_HAL_SHARED_METRIC));

		InterlockedIncrement((volatile LONG*)&m_pMem->dwSeq);

		ReleaseMutex(m_hMutex);
	}

	WriteJson(frame, quick, m_pMetrics, dwCount);
}
/////////////////////////////////////////////////////////////////////////////
