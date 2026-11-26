#include <windows.h>
#include <stdio.h>
/////////////////////////////////////////////////////////////////////////////
static void WriteMarker(LPCSTR lpMessage)
{
	char szPath[MAX_PATH];

	if (!GetModuleFileNameA(NULL, szPath, MAX_PATH))
		return;

	char* lpSlash = strrchr(szPath, '\\');

	if (lpSlash)
		lpSlash[1] = '\0';
	else
		szPath[0] = '\0';

	strcat_s(szPath, sizeof(szPath), "RtssPluginProbe.log");

	char szLine[512];
	sprintf_s(szLine, sizeof(szLine), "[%llu] %s\r\n", (unsigned long long)GetTickCount64(), lpMessage);

	HANDLE hFile = CreateFileA(szPath, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if (hFile == INVALID_HANDLE_VALUE)
		return;

	DWORD dwWritten = 0;
	WriteFile(hFile, szLine, (DWORD)strlen(szLine), &dwWritten, NULL);
	CloseHandle(hFile);
}
/////////////////////////////////////////////////////////////////////////////
extern "C" __declspec(dllexport) BOOL Start()
{
	WriteMarker("Start called");
	return TRUE;
}
/////////////////////////////////////////////////////////////////////////////
extern "C" __declspec(dllexport) void Stop()
{
	WriteMarker("Stop called");
}
/////////////////////////////////////////////////////////////////////////////
extern "C" __declspec(dllexport) BOOL Setup(HWND hWnd)
{
	if (!hWnd)
	{
		WriteMarker("Setup(NULL) called - config capability probe");
		return TRUE;
	}

	WriteMarker("Setup(HWND) called");
	return TRUE;
}
/////////////////////////////////////////////////////////////////////////////
BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved)
{
	UNREFERENCED_PARAMETER(hModule);
	UNREFERENCED_PARAMETER(dwReason);
	UNREFERENCED_PARAMETER(lpReserved);
	return TRUE;
}
/////////////////////////////////////////////////////////////////////////////
