#pragma once
/////////////////////////////////////////////////////////////////////////////
// Compatibility declarations for NDA-only NVAPI perf-policy symbols used by
// OverlayEditor. Public nvapi.h does not expose them, so the functions are
// implemented as no-op stubs returning NVAPI_OK.
/////////////////////////////////////////////////////////////////////////////
// These IDs are used as shift counts by OverlayEditor ("1 << ID").
// Use zero-based bit indices, not bit masks, to avoid shifting by >= 32.
#define NV_GPU_PERF_POLICY_ID_SW_OPERATING			0
#define NV_GPU_PERF_POLICY_ID_SW_POWER				1
#define NV_GPU_PERF_POLICY_ID_SW_THERMAL			2
#define NV_GPU_PERF_POLICY_ID_SW_UTILIZATION		3
#define NV_GPU_PERF_POLICY_ID_SW_RELIABILITY		4
#define NV_GPU_PERF_POLICY_ID_SW_SLI_GPU_BOOST_SYNC	5
/////////////////////////////////////////////////////////////////////////////
typedef struct _NV_GPU_PERF_POLICIES_INFO_PARAMS_V1
{
	NvU32 version;
	NvU32 supportedPolicyMask;
	NvU32 reserved[16];
} NV_GPU_PERF_POLICIES_INFO_PARAMS_V1;

typedef struct _NV_GPU_PERF_POLICIES_STATUS_PARAMS_V1
{
	NvU32 version;
	NvU32 requestedPolicyMask;
	NvU32 limitingPoliciesMask;
	NvU32 reserved[16];
} NV_GPU_PERF_POLICIES_STATUS_PARAMS_V1;
/////////////////////////////////////////////////////////////////////////////
static inline NvAPI_Status NvAPI_GPU_PerfPoliciesGetInfo(NvPhysicalGpuHandle hGpu, NV_GPU_PERF_POLICIES_INFO_PARAMS_V1* pInfo)
{
	UNREFERENCED_PARAMETER(hGpu);

	if (pInfo)
		pInfo->supportedPolicyMask = 0;

	return NVAPI_OK;
}

static inline NvAPI_Status NvAPI_GPU_PerfPoliciesGetStatus(NvPhysicalGpuHandle hGpu, NV_GPU_PERF_POLICIES_STATUS_PARAMS_V1* pStatus)
{
	UNREFERENCED_PARAMETER(hGpu);

	if (pStatus)
		pStatus->limitingPoliciesMask = 0;

	return NVAPI_OK;
}
