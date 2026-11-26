import ctypes
import time

from libre_panel.sensors import Reading, SensorProvider

MAPPING_NAME = "RTSSHalSharedMemory"
SIGNATURE = 0x5348414C  # 'SHAL'
VERSION = 0x00010001
MAX_METRICS = 256
MAX_NAME = 128
MAX_UNITS = 32
MAX_GROUP = 64
MAX_PATH = 260

MEMORY_FLAG_VALID = 0x00000001

QUICK_FPS = 0x00000001
QUICK_FRMTIME = 0x00000002
QUICK_CPU_FREQ = 0x00000004
QUICK_CPU_LOAD = 0x00000008
QUICK_CPU_TEMP = 0x00000010
QUICK_GPU_LOAD = 0x00000020
QUICK_GPU_TEMP = 0x00000040
QUICK_GPU_POWER = 0x00000080
QUICK_MEM_LOAD = 0x00000100
QUICK_VRAM_LOAD = 0x00000200
QUICK_PERFCAP = 0x00000400
QUICK_DISPLAY_REFRESH = 0x00000800

FILE_MAP_READ = 0x0004
ERROR_ALREADY_EXISTS = 183

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.OpenFileMappingW.argtypes = [ctypes.c_uint32, ctypes.c_int, ctypes.c_wchar_p]
kernel32.OpenFileMappingW.restype = ctypes.c_void_p
kernel32.MapViewOfFile.argtypes = [
    ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_size_t
]
kernel32.MapViewOfFile.restype = ctypes.c_void_p
kernel32.UnmapViewOfFile.argtypes = [ctypes.c_void_p]
kernel32.CloseHandle.argtypes = [ctypes.c_void_p]


class HalMetric(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("szName", ctypes.c_char * MAX_NAME),
        ("szUnits", ctypes.c_char * MAX_UNITS),
        ("szGroup", ctypes.c_char * MAX_GROUP),
        ("dwId", ctypes.c_uint32),
        ("fltValue", ctypes.c_float),
        ("fltPollingTime", ctypes.c_float),
        ("dwFlags", ctypes.c_uint32),
        ("dwReserved", ctypes.c_uint32),
    ]


class HalFrame(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("dwProcessId", ctypes.c_uint32),
        ("szProcessName", ctypes.c_char * MAX_PATH),
        ("fltFramerate", ctypes.c_float),
        ("fltFrametime", ctypes.c_float),
        ("fltFramerateMin", ctypes.c_float),
        ("fltFramerateAvg", ctypes.c_float),
        ("fltFramerateMax", ctypes.c_float),
        ("fltFramerate1Dot0PercentLow", ctypes.c_float),
        ("fltFramerate0Dot1PercentLow", ctypes.c_float),
        ("qwTimestamp", ctypes.c_ulonglong),
        ("dwFlags", ctypes.c_uint32),
        ("dwReserved", ctypes.c_uint32),
    ]


class HalQuick(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("fltFps", ctypes.c_float),
        ("fltFrametime", ctypes.c_float),
        ("fltCpuFreqMhz", ctypes.c_float),
        ("fltCpuLoad", ctypes.c_float),
        ("fltCpuTemp", ctypes.c_float),
        ("fltGpuLoad", ctypes.c_float),
        ("fltGpuTemp", ctypes.c_float),
        ("fltGpuPower", ctypes.c_float),
        ("fltMemLoad", ctypes.c_float),
        ("fltVramLoad", ctypes.c_float),
        ("fltGpuPerfCapMask", ctypes.c_float),
        ("fltDisplayRefresh", ctypes.c_float),
        ("dwValidMask", ctypes.c_uint32),
        ("dwReserved", ctypes.c_uint32),
    ]


class HalSharedMemory(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("dwSignature", ctypes.c_uint32),
        ("dwVersion", ctypes.c_uint32),
        ("dwStructSize", ctypes.c_uint32),
        ("dwFlags", ctypes.c_uint32),
        ("dwSeq", ctypes.c_uint32),
        ("dwSequence", ctypes.c_uint32),
        ("dwUpdateTick", ctypes.c_uint32),
        ("dwWriterProcessId", ctypes.c_uint32),
        ("dwMetricCount", ctypes.c_uint32),
        ("dwMetricCapacity", ctypes.c_uint32),
        ("dwReserved0", ctypes.c_uint32),
        ("dwReserved1", ctypes.c_uint32),
        ("qwHostQpcNs", ctypes.c_ulonglong),
        ("frame", HalFrame),
        ("quick", HalQuick),
        ("metrics", HalMetric * MAX_METRICS),
    ]


class RtssHalProvider(SensorProvider):
    name = "rtsshal"
    api = 1

    def __init__(self):
        self._last_qpc = 0

    def read(self):
        snapshot = self._read_snapshot()

        if snapshot is None:
            return {}

        if not (snapshot.dwFlags & MEMORY_FLAG_VALID):
            return {}

        if snapshot.qwHostQpcNs == self._last_qpc:
            return {}

        self._last_qpc = snapshot.qwHostQpcNs

        result = {}
        quick = snapshot.quick
        mask = quick.dwValidMask

        def publish(key, value, unit=""):
            if value is None:
                return
            if value != value or value > 3.4e38 or value < -3.4e38:
                return
            result[key] = Reading(key, float(value), unit, key)

        if mask & QUICK_FPS:
            publish("game.fps", quick.fltFps)
        if mask & QUICK_FRMTIME:
            publish("game.frametime", quick.fltFrametime, "ms")
        if mask & QUICK_CPU_FREQ:
            publish("cpu.freq", quick.fltCpuFreqMhz, "MHz")
        if mask & QUICK_CPU_LOAD:
            publish("cpu.load", quick.fltCpuLoad, "%")
        if mask & QUICK_CPU_TEMP:
            publish("cpu.temp", quick.fltCpuTemp, "°C")
        if mask & QUICK_GPU_LOAD:
            publish("gpu.load", quick.fltGpuLoad, "%")
        if mask & QUICK_GPU_TEMP:
            publish("gpu.temp", quick.fltGpuTemp, "°C")
        if mask & QUICK_GPU_POWER:
            publish("gpu.power", quick.fltGpuPower, "W")
        if mask & QUICK_MEM_LOAD:
            publish("mem.load", quick.fltMemLoad, "%")
        if mask & QUICK_VRAM_LOAD:
            publish("gpu.mem.load", quick.fltVramLoad, "%")
        if mask & QUICK_PERFCAP:
            publish("gpu.perfcap", quick.fltGpuPerfCapMask)
        if mask & QUICK_DISPLAY_REFRESH:
            publish("display.refresh", quick.fltDisplayRefresh, "Hz")

        return result

    def _read_snapshot(self):
        hMap = kernel32.OpenFileMappingW(FILE_MAP_READ, 0, MAPPING_NAME)

        if not hMap:
            return None

        try:
            pView = kernel32.MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, ctypes.sizeof(HalSharedMemory))

            if not pView:
                return None

            try:
                base = ctypes.cast(pView, ctypes.POINTER(HalSharedMemory)).contents

                if base.dwSignature != SIGNATURE or base.dwVersion != VERSION:
                    return None

                if base.dwStructSize != ctypes.sizeof(HalSharedMemory):
                    return None

                for _ in range(100):
                    seq1 = base.dwSeq

                    if seq1 & 1:
                        time.sleep(0)
                        continue

                    raw = ctypes.string_at(pView, ctypes.sizeof(HalSharedMemory))
                    snapshot = HalSharedMemory.from_buffer_copy(raw)
                    seq2 = base.dwSeq

                    if seq1 == seq2 and not (seq2 & 1):
                        return snapshot

                return None
            finally:
                kernel32.UnmapViewOfFile(pView)
        finally:
            kernel32.CloseHandle(hMap)
