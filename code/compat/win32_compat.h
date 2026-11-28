/*
 * win32_compat.h - minimal Win32 surface for a native (non-Windows) build of OpenTS.
 *
 * Only the declarations the engine actually uses are here. Implementations live in
 * code/win32_compat.cpp. Nothing in this file is used by the supported Windows build:
 * it is reached only through the headers in code/compat/, which the native build puts
 * on the include path in place of the Windows SDK.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <climits>
#include <cstdio>
#include <ctime>
#include <cstdarg>
#include <cctype>
#include <pthread.h>
#include <strings.h>

/* ---------- SAL / annotation macros (MSVC-only in the real SDK) ---------- */
#define _In_
#define _In_opt_
#define _Out_
#define _Out_opt_
#define _Inout_
#define _Inout_opt_
#define _In_z_
#define _Out_z_cap_(x)
#define _Printf_format_string_
#define _Success_(x)
#define IN
#define OUT
#define TEXT(x) x

/* ---------- calling conventions ---------- */
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef WINAPI
#define WINAPI
#endif
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __cdecl
#define __cdecl
#endif
#ifndef __declspec
/* clang supports __declspec with -fdeclspec; nothing to do. */
#endif

/* ---------- fundamental types ---------- */
typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef uint32_t DWORD;
typedef uint64_t DWORD64;
typedef uint64_t QWORD;
typedef int INT;
typedef unsigned int UINT;
typedef long LONG;
typedef unsigned long ULONG;
typedef short SHORT;
typedef unsigned short USHORT;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef int8_t INT8;
typedef uint8_t UINT8;
typedef int16_t INT16;
typedef uint16_t UINT16;
typedef int32_t INT32;
typedef uint32_t UINT32;
typedef int64_t INT64;
typedef uint64_t UINT64;
typedef uint64_t ULONGLONG;
typedef uintptr_t ULONG_PTR;
typedef intptr_t LONG_PTR;
typedef intptr_t INT_PTR;
typedef uintptr_t DWORD_PTR;
typedef size_t SIZE_T;
typedef float FLOAT;
typedef double DOUBLE;
typedef DWORD LCID;
typedef WORD LANGID;
typedef int32_t HRESULT;
typedef DWORD COLORREF;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef wchar_t *LPWSTR;
typedef const wchar_t *LPCWSTR;
typedef void *PVOID;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HDC;
typedef void *HINSTANCE;
typedef void *HMODULE;
typedef void *HICON;
typedef void *HCURSOR;
typedef void *HBRUSH;
typedef void *HPEN;
typedef void *HFONT;
typedef void *HBITMAP;
typedef void *HGDIOBJ;
typedef void *HRGN;
typedef void *HPALETTE;
typedef void *HMENU;
typedef void *HKEY;
typedef void *HKL;
typedef void *HMONITOR;
typedef void *HKL;
typedef WORD ATOM;
typedef WORD VK;
typedef uintptr_t WPARAM;
typedef uintptr_t UINT_PTR;
typedef void *HGLOBAL;
typedef void *HLOCAL;
typedef int errno_t;
typedef struct tagMSG *LPMSG;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef WNDPROC FARPROC;
typedef BOOL (CALLBACK *THREAD_START_ROUTINE)(LPVOID);

#define FALSE 0
#define TRUE 1
#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#define _MAX_PATH_COMPAT 260
#define INFINITE 0xFFFFFFFFu
#define WAIT_OBJECT_0 0x00000000u
#define WAIT_ABANDONED 0x00000080u
#define WAIT_TIMEOUT 0x00000102u
#define WAIT_FAILED 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define INVALID_SOCKET (~0)
#define SOCKET_ERROR (-1)
#define SW_SHOW 5
#define SW_HIDE 0
#define SW_RESTORE 9
#define MUTEX_ALL_ACCESS 0x1F0001
#define LANG_USER_DEFAULT 0x0400
#define TIME_NOMINUTESORSECONDS 0x0001
#define TIME_NOSECONDS 0x0002
#define DRIVE_FIXED 3
#define GetFileExInfoStandard 0
#define MWT_IDENTITY 1
#define DEFAULT_PITCH 0x00
#define TRANSPARENT 1
#define OPAQUE 2
#define TA_LEFT 0
#define TA_CENTER 6
#define TA_RIGHT 2
#define WM_CANCELMODE 0x001F
#define WM_CAPTURECHANGED 0x021D
#define WM_EXITMENULOOP 0x0212
#define WM_EXITSIZEMOVE 0x0232
#define MAPVK_VK_TO_VSC 0
#define MAPVK_VSC_TO_VK 1
#define MAPVK_VK_TO_CHAR 2
#define MAPVK_VSC_TO_VK_EX 3
#define MAPVK_VK_TO_VSC_EX 4
#define IMAGE_NT_OPTIONAL_HDR32_MAGIC 0x010B

/* ---------- structs ---------- */
typedef struct { DWORD dwLowDateTime; DWORD dwHighDateTime; } FILETIME;
typedef struct {
	WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME;
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { LONG x, y; } POINT;
typedef struct { LONG cx, cy; } SIZE;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct {
	UINT cbSize, style;
	WNDPROC lpfnWndProc;
	int cbClsExtra, cbWndExtra;
	HINSTANCE hInstance;
	HICON hIcon;
	HCURSOR hCursor;
	HBRUSH hbrBackground;
	LPCSTR lpszMenuName;
	LPCSTR lpszClassName;
} WNDCLASSA;
typedef struct {
	HWND hwnd;
	HDC hdc;
	int fErase;
	RECT rcPaint;
	int fRestore, fIncUpdate;
	BYTE rgbReserved[32];
} PAINTSTRUCT;
typedef struct {
	DWORD biSize;
	LONG biWidth, biHeight;
	WORD biPlanes, biBitCount;
	DWORD biCompression, biSizeImage;
	LONG biXPelsPerMeter, biYPelsPerMeter;
	DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;
typedef struct { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO;
typedef struct { LONG bmType, bmWidth, bmHeight, bmWidthBytes; WORD bmPlanes, bmBitsPixel; LPVOID bmBits; } BITMAP;
typedef struct {
	BITMAP dsBm;
	BITMAPINFOHEADER dsBmih;
	DWORD dsBitfields[3];
	HANDLE dshSection;
	DWORD dsOffset;
} DIBSECTION;
typedef struct { BYTE peRed, peGreen, peBlue, peFlags; } PALETTEENTRY;
typedef struct {
	LONG lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight;
	BYTE lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision,
	    lfQuality, lfPitchAndFamily;
	CHAR lfFaceName[32];
} LOGFONT;
typedef struct {
	LONG tmHeight, tmAscent, tmDescent, tmInternalLeading, tmExternalLeading, tmAveCharWidth,
	    tmMaxCharWidth, tmWeight, tmOverhang, tmDigitizedAspectX, tmDigitizedAspectY;
	wchar_t tmFirstChar, tmLastChar, tmDefaultChar, tmBreakChar;
	BYTE tmItalic, tmUnderlined, tmStruckOut, tmPitchAndFamily, tmCharSet;
} TEXTMETRIC;
typedef struct {
	pthread_mutex_t Mutex;
	LONG LockCount;
	HANDLE OwningThread;
	void *LockSemaphore;
	ULONG_PTR SpinCount;
	int Initialized;
} CRITICAL_SECTION;
typedef struct { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct {
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow;
	DWORD dwReserved0, dwReserved1;
	CHAR cFileName[260];
	CHAR cAlternateFileName[14];
} WIN32_FIND_DATAA;
typedef struct {
	DWORD dwFileAttributes;
	FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
	DWORD nFileSizeHigh, nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA;
typedef union { struct { DWORD LowPart; LONG HighPart; }; int64_t QuadPart; } LARGE_INTEGER;
typedef struct { WORD wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; WORD nBlockAlign, wBitsPerSample, cbSize; } WAVEFORMATEX;
typedef struct { DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId; CHAR szCSDVersion[128]; } OSVERSIONINFOA;
typedef struct { DWORD dwLength, dwMemoryLoad; uint64_t ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual; } MEMORYSTATUSEX;
typedef enum { ProcessPowerThrottling = 4 } PROCESS_INFORMATION_CLASS;
#define PROCESS_POWER_THROTTLING_CURRENT_VERSION 1
typedef struct { ULONG Version; ULONG ControlMask; ULONG StateMask; } PROCESS_POWER_THROTTLING_STATE;

/* ---------- constants ---------- */
#define FILE_ATTRIBUTE_READONLY 0x0001
#define FILE_ATTRIBUTE_HIDDEN 0x0002
#define FILE_ATTRIBUTE_SYSTEM 0x0004
#define FILE_ATTRIBUTE_DIRECTORY 0x0010
#define FILE_ATTRIBUTE_ARCHIVE 0x0020
#define FILE_ATTRIBUTE_NORMAL 0x0080
#define FILE_ATTRIBUTE_TEMPORARY 0x0100
#define FILE_ATTRIBUTE_OFFLINE 0x1000
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define MOVEFILE_REPLACE_EXISTING 0x1
#define MOVEFILE_COPY_ALLOWED 0x2
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_EXECUTE_READWRITE 0x40
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define MEM_FREE 0x10000
#define GMEM_FIXED 0
#define GMEM_MOVEABLE 0x0002
#define CP_ACP 0
#define CP_OEMCP 1
#define CP_UTF8 65001
#define MB_OK 0x00000000
#define MB_OKCANCEL 0x00000001
#define MB_YESNO 0x00000004
#define MB_ICONERROR 0x00000010
#define MB_ICONWARNING 0x00000030
#define MB_ICONINFORMATION 0x00000040
#define MB_DEFBUTTON1 0
#define IDOK 1
#define IDCANCEL 2
#define IDYES 6
#define IDNO 7
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_NO_MORE_FILES 18
#define ERROR_ALREADY_EXISTS 183
#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE ((DWORD)-12)
#define SM_CXDRAG 68
#define SM_CYDRAG 69
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_CMONITORS 80
#define SRCCOPY 0x00CC0020u
#define DIB_RGB_COLORS 0
#define BI_RGB 0
#define BI_BITFIELDS 3
#define COLORONCOLOR 3
#define BLACKNESS 0x42
#define WHITENESS 0xFF0062
#define ATTACH_PARENT_PROCESS ((DWORD)-1)
#define _MCW_EM 0x0008001F
#define _MCW_RC 0x00000300
#define _MCW_DN 0x03000000
#define _CW_DEFAULT (_MCW_DN | _MCW_RC | _MCW_EM)
#define FW_NORMAL 400
#define DEFAULT_CHARSET 1
#define DEFAULT_GUI_FONT 17
#define ANSI_CHARSET 0
#define MAXIMUM_WAIT_OBJECTS 64

#define LOWORD(l) ((WORD)(((uintptr_t)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((uintptr_t)(l)) >> 16) & 0xffff))
#define MAKELONG(a, b) ((LONG)(((WORD)(a)) | (((DWORD)((WORD)(b))) << 16)))
#define MAKEWORD(a, b) ((WORD)(((BYTE)(a)) | (((WORD)((BYTE)(b))) << 8)))
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r)) | (((BYTE)(g)) << 8) | (((BYTE)(b)) << 16)))
#define MAKEINTRESOURCEA(i) ((LPCSTR)(uintptr_t)(i))


#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_CANCEL 0x03
#define VK_MBUTTON 0x04
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_CLEAR 0x0C
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_SNAPSHOT 0x2C
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_LWIN 0x5B
#define VK_RWIN 0x5C
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL 0x6E
#define VK_DIVIDE 0x6F
#define VK_NUMLOCK 0x90
#define VK_SCROLL 0x91
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_HELP 0x2F
#define VK_SELECT 0x29
#define VK_EXECUTE 0x2B
#define VK_SLEEP 0x5F
#define VK_VOLUME_MUTE 0xAD
#define VK_VOLUME_DOWN 0xAE
#define VK_VOLUME_UP 0xAF
#define VK_MEDIA_NEXT_TRACK 0xB0
#define VK_MEDIA_PREV_TRACK 0xB1
#define VK_MEDIA_STOP 0xB2
#define VK_MEDIA_PLAY_PAUSE 0xB3
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5
#define VK_NUMPAD0 0x60
#define VK_NUMPAD1 0x61
#define VK_NUMPAD2 0x62
#define VK_NUMPAD3 0x63
#define VK_NUMPAD4 0x64
#define VK_NUMPAD5 0x65
#define VK_NUMPAD6 0x66
#define VK_NUMPAD7 0x67
#define VK_NUMPAD8 0x68
#define VK_NUMPAD9 0x69
#define VK_APPS 0x5D
#define VK_OEM_1 0xBA
#define VK_OEM_PLUS 0xBB
#define VK_OEM_COMMA 0xBC
#define VK_OEM_MINUS 0xBD
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_2 0xBF
#define VK_OEM_3 0xC0
#define VK_OEM_4 0xDB
#define VK_OEM_5 0xDC
#define VK_OEM_6 0xDD
#define VK_OEM_7 0xDE


/* ---------- PE image structures (the sync hook walks the loaded image) ---------- */
typedef struct _IMAGE_DOS_HEADER { WORD e_magic, e_cblp, e_cp, e_crlc, e_cparhdr, e_minalloc, e_maxalloc, e_ss, e_sp, e_csum, e_ip, e_cs, e_lfarlc, e_ovno, e_res[4], e_oemid, e_oeminfo, e_res2[10]; LONG e_lfanew; } IMAGE_DOS_HEADER;
typedef struct _IMAGE_FILE_HEADER { WORD Machine, NumberOfSections; DWORD TimeDateStamp, PointerToSymbolTable, NumberOfSymbols; WORD SizeOfOptionalHeader, Characteristics; } IMAGE_FILE_HEADER;
typedef struct _IMAGE_DATA_DIRECTORY { DWORD VirtualAddress, Size; } IMAGE_DATA_DIRECTORY;
typedef struct _IMAGE_OPTIONAL_HEADER32 {
	WORD Magic, MajorLinkerVersion, MinorLinkerVersion; DWORD SizeOfCode, SizeOfInitializedData, SizeOfUninitializedData;
	DWORD AddressOfEntryPoint, BaseOfCode, BaseOfData, ImageBase, SectionAlignment, FileAlignment;
	WORD MajorOperatingSystemVersion, MinorOperatingSystemVersion, MajorImageVersion, MinorImageVersion, MajorSubsystemVersion, MinorSubsystemVersion;
	DWORD Win32VersionValue, SizeOfImage, SizeOfHeaders, CheckSum; WORD Subsystem, DllCharacteristics;
	DWORD SizeOfStackReserve, SizeOfStackCommit, SizeOfHeapReserve, SizeOfHeapCommit, LoaderFlags, NumberOfRvaAndSizes;
	IMAGE_DATA_DIRECTORY DataDirectory[16];
} IMAGE_OPTIONAL_HEADER32, IMAGE_OPTIONAL_HEADER;
typedef struct _IMAGE_NT_HEADERS32 { DWORD Signature; IMAGE_FILE_HEADER FileHeader; IMAGE_OPTIONAL_HEADER32 OptionalHeader; } IMAGE_NT_HEADERS32, IMAGE_NT_HEADERS;
typedef struct _IMAGE_SECTION_HEADER { BYTE Name[8]; union { DWORD PhysicalAddress, VirtualSize; }; DWORD VirtualAddress, SizeOfRawData, PointerToRawData, PointerToRelocations, PointerToLinenumbers; WORD NumberOfRelocations, NumberOfLinenumbers; DWORD Characteristics; } IMAGE_SECTION_HEADER;
#define IMAGE_SIZEOF_SHORT_NAME 8

/* ---------- legacy Win32 bits still referenced by the engine ---------- */
typedef struct { DWORD dwLength; DWORD dwMemoryLoad; DWORD dwTotalPhys, dwAvailPhys, dwTotalPageFile, dwAvailPageFile, dwTotalVirtual, dwAvailVirtual; } MEMORYSTATUS;
struct timeb { time_t time; unsigned short millitm; short timezone; short dstflag; };
/* glibc 32-bit exports ftime with C linkage; the engine calls it through <sys/timeb.h>. */
extern "C" int ftime(struct timeb *tb);
#define O_BINARY 0
#define O_TEXT 0
#define GM_ADVANCED 2
#define OUT_RASTER_PRECIS 6
#define OUT_TT_PRECIS 4
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define PROOF_QUALITY 2
#define ANTIALIASED_QUALITY 4
#define VK_SEPARATOR 0x6C
#define VK_XBUTTON1 0x05
#define VK_XBUTTON2 0x06
#define VK_F13 0x7C
#define VK_F14 0x7D
#define VK_F15 0x7E
#define VK_F16 0x7F
#define VK_F17 0x80
#define VK_F18 0x81
#define VK_F19 0x82
#define VK_F20 0x83
#define VK_F21 0x84
#define VK_F22 0x85
#define VK_F23 0x86
#define VK_F24 0x87
#define GetRValue(rgb) ((BYTE)((rgb) & 0xff))
#define GetGValue(rgb) ((BYTE)(((rgb) >> 8) & 0xff))
#define GetBValue(rgb) ((BYTE)(((rgb) >> 16) & 0xff))
UINT GetACP(void);
BOOL InitCommonControls(void);
int InitCommonControlsEx(const void *controls);
BOOL CompareFileTime(const FILETIME *a, const FILETIME *b);
DWORD GetDoubleClickTime(void);


typedef union { struct { DWORD LowPart; DWORD HighPart; }; uint64_t QuadPart; } ULARGE_INTEGER;
#ifdef _UNICODE
typedef wchar_t TCHAR;
typedef const wchar_t *LPCTSTR;
#define _T(x) L##x
#else
typedef char TCHAR;
typedef const char *LPCTSTR;
#define _T(x) x
#endif
#define CopyFile CopyFileA
#define IMAGE_DOS_SIGNATURE 0x5A4D
#define IMAGE_NT_SIGNATURE 0x00004550
#define FF_SWISS 0x10
#define SM_CXDOUBLECLK 36
#define SM_CYDOUBLECLK 37
#define VK_OEM_8 0xDF
#define VK_OEM_102 0xE2
int SetStretchBltMode(HDC dc, int mode);
int SetGraphicsMode(HDC dc, int mode);
int GetGraphicsMode(HDC dc);
BOOL FileTimeToLocalFileTime(const FILETIME *in, FILETIME *out);
BOOL LocalFileTimeToFileTime(const FILETIME *in, FILETIME *out);
UINT GetWindowsDirectoryA(LPSTR buffer, UINT size);
UINT GetSystemDirectoryA(LPSTR buffer, UINT size);
void GlobalMemoryStatus(MEMORYSTATUS *status);
LPWSTR *CommandLineToArgvW(LPCWSTR command_line, int *count);

/* File, time and version APIs used by the save/load, stats and startup paths. */
BOOL GetDiskFreeSpaceExA(LPCSTR dir, ULARGE_INTEGER *available, ULARGE_INTEGER *total, ULARGE_INTEGER *free_total);
BOOL GetFileAttributesExA(LPCSTR name, DWORD info_level, WIN32_FILE_ATTRIBUTE_DATA *data);
DWORD GetFileVersionInfoSizeA(LPCSTR name, DWORD *handle);
BOOL GetFileVersionInfoA(LPCSTR name, DWORD handle, DWORD size, LPVOID data);
BOOL VerQueryValueA(LPCVOID data, LPCSTR sub_block, LPVOID *result, UINT *size);
int GetDateFormatA(LANGID locale, DWORD flags, const SYSTEMTIME *date, LPCSTR format, LPSTR output, int size);
int GetTimeFormatA(LANGID locale, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR output, int size);
HLOCAL LocalFree(HLOCAL mem);
HANDLE CreateMutexA(SECURITY_ATTRIBUTES *sa, BOOL initial, LPCSTR name);
HANDLE OpenMutexA(DWORD access, BOOL inherit, LPCSTR name);
ULONGLONG GetTickCount64(void);
void Debug_Init(void);

/* MSVC CRT aligned allocation used by the bgfx allocator. */
void *_aligned_malloc(size_t size, size_t alignment);
void _aligned_free(void *ptr);
void *_aligned_realloc(void *ptr, size_t size, size_t alignment);

/* GDI entry points kept linkable for the fallback surface and text paths. */
BOOL StretchBlt(HDC dst, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh, DWORD rop);
BOOL ModifyWorldTransform(HDC dc, const void *matrix, DWORD mode);
UINT SetTextAlign(HDC dc, UINT align);
HFONT CreateFontIndirectA(const LOGFONT *font);
BOOL GetTextMetricsA(HDC dc, TEXTMETRIC *metrics);
BOOL GetTextExtentPoint32A(HDC dc, LPCSTR text, int len, SIZE *size);
BOOL DPtoLP(HDC dc, POINT *points, int count);
BOOL SetViewportOrgEx(HDC dc, int x, int y, POINT *old);
BOOL SetWindowOrgEx(HDC dc, int x, int y, POINT *old);

/* Window subclassing, focus and keyboard helpers from the SDL window layer. */
typedef LRESULT (CALLBACK *SUBCLASSPROC)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL SetWindowSubclass(HWND wnd, SUBCLASSPROC proc, UINT_PTR id, DWORD_PTR ref);
BOOL RemoveWindowSubclass(HWND wnd, SUBCLASSPROC proc, UINT_PTR id);
LRESULT DefSubclassProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp);
HWND SetFocus(HWND wnd);
HWND GetCapture(void);
UINT MapVirtualKeyExW(UINT code, UINT type, HKL layout);
LPWSTR CharUpperW(LPWSTR str);
bool SDL_RegisterApp(const char *name, uint32_t style, void *inst);
void SDL_UnregisterApp(void);

/* ---------- kernel32 ---------- */
extern DWORD g_win32_compat_last_error;
DWORD GetLastError(void);
void SetLastError(DWORD err);
HANDLE GetStdHandle(DWORD which);
HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, SECURITY_ATTRIBUTES *sa, DWORD creation, DWORD flags, HANDLE tmpl);
HANDLE CreateFileW(LPCWSTR name, DWORD access, DWORD share, SECURITY_ATTRIBUTES *sa, DWORD creation, DWORD flags, HANDLE tmpl);
BOOL ReadFile(HANDLE h, LPVOID buf, DWORD to_read, DWORD *read, void *overlapped);
BOOL WriteFile(HANDLE h, const void *buf, DWORD to_write, DWORD *written, void *overlapped);
BOOL CloseHandle(HANDLE h);
DWORD SetFilePointer(HANDLE h, LONG distance, LONG *high, DWORD method);
BOOL SetEndOfFile(HANDLE h);
BOOL FlushFileBuffers(HANDLE h);
DWORD GetFileSize(HANDLE h, DWORD *high);
BOOL GetFileSizeEx(HANDLE h, LARGE_INTEGER *size);
DWORD GetFileAttributesA(LPCSTR name);
BOOL SetFileAttributesA(LPCSTR name, DWORD attributes);
BOOL CreateDirectoryA(LPCSTR path, SECURITY_ATTRIBUTES *sa);
BOOL RemoveDirectoryA(LPCSTR path);
BOOL DeleteFileA(LPCSTR path);
BOOL MoveFileA(LPCSTR from, LPCSTR to);
BOOL MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags);
BOOL CopyFileA(LPCSTR from, LPCSTR to, BOOL fail_if_exists);
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data);
BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *data);
BOOL FindClose(HANDLE h);
DWORD GetCurrentDirectoryA(DWORD size, LPSTR buffer);
BOOL SetCurrentDirectoryA(LPCSTR path);
DWORD GetFullPathNameA(LPCSTR name, DWORD size, LPSTR buffer, LPSTR *file_part);
DWORD GetTempPathA(DWORD size, LPSTR buffer);
UINT GetDriveTypeA(LPCSTR root);
DWORD GetLogicalDrives(void);
BOOL DeleteFileW(LPCWSTR path);
DWORD GetFileAttributesW(LPCWSTR name);
HANDLE CreateEventA(SECURITY_ATTRIBUTES *sa, BOOL manual_reset, BOOL initial, LPCSTR name);
BOOL SetEvent(HANDLE h);
BOOL ResetEvent(HANDLE h);
DWORD WaitForSingleObject(HANDLE h, DWORD ms);
DWORD WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL wait_all, DWORD ms);
void InitializeCriticalSection(CRITICAL_SECTION *cs);
void EnterCriticalSection(CRITICAL_SECTION *cs);
BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs);
void LeaveCriticalSection(CRITICAL_SECTION *cs);
void DeleteCriticalSection(CRITICAL_SECTION *cs);
HANDLE CreateThread(SECURITY_ATTRIBUTES *sa, SIZE_T stack, THREAD_START_ROUTINE fn, LPVOID param, DWORD flags, DWORD *id);
BOOL SetThreadPriority(HANDLE thread, int priority);
DWORD GetCurrentThreadId(void);
DWORD GetCurrentProcessId(void);
HANDLE GetCurrentProcess(void);
HANDLE GetCurrentThread(void);
void Sleep(DWORD ms);
DWORD GetTickCount(void);
DWORD timeGetTime(void);
UINT timeBeginPeriod(UINT ms);
UINT timeEndPeriod(UINT ms);
BOOL QueryPerformanceCounter(LARGE_INTEGER *value);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *value);
void GetLocalTime(SYSTEMTIME *st);
void GetSystemTime(SYSTEMTIME *st);
BOOL SystemTimeToFileTime(const SYSTEMTIME *st, FILETIME *ft);
BOOL FileTimeToSystemTime(const FILETIME *ft, SYSTEMTIME *st);
void GetSystemTimeAsFileTime(FILETIME *ft);
HMODULE GetModuleHandleA(LPCSTR name);
HMODULE GetModuleHandleW(LPCWSTR name);
DWORD GetModuleFileNameA(HMODULE module, LPSTR buffer, DWORD size);
DWORD GetModuleFileNameW(HMODULE module, LPWSTR buffer, DWORD size);
HMODULE LoadLibraryA(LPCSTR name);
HMODULE LoadLibraryW(LPCWSTR name);
FARPROC GetProcAddress(HMODULE module, LPCSTR name);
BOOL FreeLibrary(HMODULE module);
void *VirtualAlloc(void *address, SIZE_T size, DWORD type, DWORD protect);
BOOL VirtualFree(void *address, SIZE_T size, DWORD type);
BOOL VirtualProtect(void *address, SIZE_T size, DWORD new_protect, DWORD *old_protect);
HANDLE GetProcessHeap(void);
LPVOID HeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes);
BOOL HeapFree(HANDLE heap, DWORD flags, LPVOID mem);
HGLOBAL GlobalAlloc(UINT flags, SIZE_T bytes);
HGLOBAL GlobalFree(HGLOBAL mem);
DWORD GlobalSize(HGLOBAL mem);
LPVOID GlobalLock(HGLOBAL mem);
BOOL GlobalUnlock(HGLOBAL mem);
int MessageBoxA(HWND owner, LPCSTR text, LPCSTR caption, UINT type);
int MessageBoxW(HWND owner, LPCWSTR text, LPCWSTR caption, UINT type);
LPSTR GetCommandLineA(void);
LPWSTR GetCommandLineW(void);
DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buffer, DWORD size);
BOOL SetEnvironmentVariableA(LPCSTR name, LPCSTR value);
void OutputDebugStringA(LPCSTR text);
void OutputDebugStringW(LPCWSTR text);
BOOL IsDebuggerPresent(void);
void DebugBreak(void);
int GetSystemMetrics(int index);
BOOL GetVersionExA(OSVERSIONINFOA *info);
BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *status);
BOOL SetProcessInformation(HANDLE process, PROCESS_INFORMATION_CLASS type, LPVOID info, DWORD size);
LANGID GetUserDefaultUILanguage(void);
int MultiByteToWideChar(UINT codepage, DWORD flags, LPCSTR src, int src_len, LPWSTR dst, int dst_len);
int WideCharToMultiByte(UINT codepage, DWORD flags, LPCWSTR src, int src_len, LPSTR dst, int dst_len, LPCSTR def, BOOL *used_def);
LPSTR CharUpperA(LPSTR str);
LPSTR CharLowerA(LPSTR str);
int lstrlenA(LPCSTR str);
int lstrlenW(LPCWSTR str);
LPSTR lstrcpyA(LPSTR dst, LPCSTR src);
int wsprintfA(LPSTR dst, LPCSTR fmt, ...);
DWORD GetCurrentDirectoryW(DWORD size, LPWSTR buffer);
DWORD ExpandEnvironmentStringsA(LPCSTR src, LPSTR dst, DWORD size);
BOOL SetConsoleCtrlHandler(void *handler, BOOL add);

/* ---------- user32 / GDI (stubs sufficient for linking) ---------- */
HDC GetDC(HWND wnd);
int ReleaseDC(HWND wnd, HDC dc);
HDC CreateCompatibleDC(HDC dc);
BOOL DeleteDC(HDC dc);
HGDIOBJ SelectObject(HDC dc, HGDIOBJ obj);
BOOL DeleteObject(HGDIOBJ obj);
BOOL GdiFlush(void);
HBITMAP CreateDIBSection(HDC dc, const BITMAPINFO *info, UINT usage, void **bits, HANDLE section, DWORD offset);
HBITMAP CreateCompatibleBitmap(HDC dc, int width, int height);
HFONT CreateFontA(int height, int width, int escapement, int orientation, int weight, DWORD italic, DWORD underline, DWORD strike, DWORD charset, DWORD out_precision, DWORD clip_precision, DWORD quality, DWORD pitch, LPCSTR face);
HGDIOBJ GetStockObject(int index);
COLORREF SetTextColor(HDC dc, COLORREF color);
COLORREF SetBkColor(HDC dc, COLORREF color);
int SetBkMode(HDC dc, int mode);
BOOL TextOutA(HDC dc, int x, int y, LPCSTR text, int count);
BOOL BitBlt(HDC dst, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop);
int StretchDIBits(HDC dc, int xd, int yd, int wd, int hd, int xs, int ys, int ws, int hs, const void *bits, const BITMAPINFO *info, UINT usage, DWORD rop);
BOOL SetDIBitsToDevice(HDC dc, int x, int y, DWORD w, DWORD h, int src_x, int src_y, UINT start, UINT lines, const void *bits, const BITMAPINFO *info, UINT usage);
HCURSOR SetCursor(HCURSOR cursor);
HCURSOR LoadCursorA(HINSTANCE inst, LPCSTR name);
BOOL ShowWindow(HWND wnd, int cmd);
BOOL SetWindowPos(HWND wnd, HWND after, int x, int y, int cx, int cy, UINT flags);
HWND SetCapture(HWND wnd);
BOOL ReleaseCapture(void);
BOOL GetClientRect(HWND wnd, RECT *rect);
BOOL GetWindowRect(HWND wnd, RECT *rect);
BOOL InvalidateRect(HWND wnd, const RECT *rect, BOOL erase);
BOOL UpdateWindow(HWND wnd);
ATOM RegisterClassA(const WNDCLASSA *cls);
HWND CreateWindowExA(DWORD ex_style, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param);
LRESULT DefWindowProcA(HWND wnd, UINT msg, WPARAM wp, LPARAM lp);
LRESULT CallWindowProcA(WNDPROC proc, HWND wnd, UINT msg, WPARAM wp, LPARAM lp);
BOOL PeekMessageA(MSG *msg, HWND wnd, UINT min, UINT max, UINT remove);
BOOL GetMessageA(MSG *msg, HWND wnd, UINT min, UINT max);
BOOL TranslateMessage(const MSG *msg);
LRESULT DispatchMessageA(const MSG *msg);
BOOL PostMessageA(HWND wnd, UINT msg, WPARAM wp, LPARAM lp);
void PostQuitMessage(int code);
void PostQuitMessageA(int code);
LRESULT SendMessageA(HWND wnd, UINT msg, WPARAM wp, LPARAM lp);
UINT_PTR SetTimer(HWND wnd, UINT_PTR id, UINT elapse, void *proc);
BOOL KillTimer(HWND wnd, UINT_PTR id);
int GetKeyState(int vk);
short GetAsyncKeyState(int vk);
BOOL SetForegroundWindow(HWND wnd);
HWND GetForegroundWindow(void);
BOOL DestroyWindow(HWND wnd);
BOOL IsWindow(HWND wnd);
BOOL IsWindowVisible(HWND wnd);
int GetWindowLongA(HWND wnd, int index);
int SetWindowLongA(HWND wnd, int index, int value);
HICON LoadIconA(HINSTANCE inst, LPCSTR name);
BOOL AdjustWindowRect(RECT *rect, DWORD style, BOOL menu);
BOOL ClientToScreen(HWND wnd, POINT *pt);
BOOL ScreenToClient(HWND wnd, POINT *pt);
BOOL SetWindowTextA(HWND wnd, LPCSTR text);
int GetWindowTextA(HWND wnd, LPSTR buffer, int size);
BOOL ClipCursor(const RECT *rect);
BOOL GetCursorPos(POINT *pt);
BOOL SetCursorPos(int x, int y);
int ShowCursor(BOOL show);
HKL GetKeyboardLayout(DWORD thread);
int ToUnicodeEx(UINT vk, UINT scan, const BYTE *state, LPWSTR buffer, int size, UINT flags, HKL layout);
int MapVirtualKeyA(UINT code, UINT type);
UINT MapVirtualKeyExA(UINT code, UINT type, HKL layout);
int GetKeyboardLayoutList(int count, HKL *list);

/* ---------- advapi32 (registry, mapped onto an ini-style file) ---------- */
#define HKEY_CLASSES_ROOT ((HKEY)(uintptr_t)0x80000000)
#define HKEY_CURRENT_USER ((HKEY)(uintptr_t)0x80000001)
#define HKEY_LOCAL_MACHINE ((HKEY)(uintptr_t)0x80000002)
#define KEY_READ 0x20019
#define KEY_WRITE 0x20006
#define KEY_ALL_ACCESS 0xF003F
#define KEY_QUERY_VALUE 0x0001
#define KEY_SET_VALUE 0x0002
#define REG_SZ 1
#define REG_BINARY 3
#define REG_DWORD 4
#define REG_MULTI_SZ 7
#define REG_OPTION_NON_VOLATILE 0
LONG RegOpenKeyExA(HKEY root, LPCSTR sub, DWORD options, DWORD access, HKEY *result);
LONG RegCreateKeyExA(HKEY root, LPCSTR sub, DWORD reserved, LPSTR cls, DWORD options, DWORD access, SECURITY_ATTRIBUTES *sa, HKEY *result, DWORD *disposition);
LONG RegCloseKey(HKEY key);
LONG RegQueryValueExA(HKEY key, LPCSTR name, DWORD *reserved, DWORD *type, BYTE *data, DWORD *size);
LONG RegSetValueExA(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size);
LONG RegDeleteValueA(HKEY key, LPCSTR name);
LONG RegEnumKeyExA(HKEY key, DWORD index, LPSTR name, DWORD *name_size, DWORD *reserved, LPSTR cls, DWORD *cls_size, FILETIME *last_write);
LONG RegDeleteKeyA(HKEY key, LPCSTR sub);


/* Unsuffixed names: the engine uses the ANSI variants without the A suffix. */
#define GetFileAttributes GetFileAttributesA
#define CreateDirectory CreateDirectoryA
#define FindFirstFile FindFirstFileA
#define FindNextFile FindNextFileA
#define DeleteFile DeleteFileA
#define MoveFile MoveFileA
#define CreateFile CreateFileA
#define LoadLibrary LoadLibraryA
#define GetModuleHandle GetModuleHandleA
#define GetModuleFileName GetModuleFileNameA
#define MessageBox MessageBoxA
#define LoadString LoadStringA
#define OutputDebugString OutputDebugStringA
#define GetDiskFreeSpaceEx GetDiskFreeSpaceExA
#define GetFileAttributesEx GetFileAttributesExA
#define GetFileVersionInfoSize GetFileVersionInfoSizeA
#define GetFileVersionInfo GetFileVersionInfoA
#define VerQueryValue VerQueryValueA
#define GetDateFormat GetDateFormatA
#define GetTimeFormat GetTimeFormatA
#define CreateMutex CreateMutexA
#define OpenMutex OpenMutexA
#define CreateFontIndirect CreateFontIndirectA
#define CreateFont CreateFontA
#define GetTextMetrics GetTextMetricsA
#define GetTextExtentPoint32 GetTextExtentPoint32A
#define TextOut TextOutA
#define SetCurrentDirectory SetCurrentDirectoryA
#define DefWindowProc DefWindowProcA
#define RegisterClass RegisterClassA
#define CreateWindowEx CreateWindowExA
#define GetWindowText GetWindowTextA
#define SetWindowText SetWindowTextA
#define GetWindowLong GetWindowLongA
#define SetWindowLong SetWindowLongA
#define PeekMessage PeekMessageA
#define GetMessage GetMessageA
#define DispatchMessage DispatchMessageA
#define PostMessage PostMessageA
#define SendMessage SendMessageA
#define TranslateMessage TranslateMessageA
#define CallWindowProc CallWindowProcA
#define LoadCursor LoadCursorA
#define LoadIcon LoadIconA
#define DefWindowProcW DefWindowProcA
#define FindWindow FindWindowA
#define FindWindowEx FindWindowExA
#define GetWindowTextLength GetWindowTextLengthA
#define MapVirtualKey MapVirtualKeyA
#define CharUpper CharUpperA
#define CharLower CharLowerA
#define lstrlen lstrlenA
#define lstrcpy lstrcpyA
#define wsprintf wsprintfA
#define GetVersionEx GetVersionExA
#define RegOpenKeyEx RegOpenKeyExA
#define RegQueryValueEx RegQueryValueExA
#define RegSetValueEx RegSetValueExA
#define RegCreateKeyEx RegCreateKeyExA
#define RegDeleteKey RegDeleteKeyA
#define RegEnumKeyEx RegEnumKeyExA
#define RegDeleteValue RegDeleteValueA
typedef WIN32_FIND_DATAA WIN32_FIND_DATA;
typedef OSVERSIONINFOA OSVERSIONINFO;

/* GDI additions the dialog and preview code call. */
int SaveDC(HDC dc);
BOOL RestoreDC(HDC dc, int saved);
int GetObjectA(HGDIOBJ obj, int size, void *data);
#define GetObject GetObjectA
BOOL AttachConsole(DWORD pid);
BOOL FreeConsole(void);
unsigned long inet_addr(const char *address);
char *inet_ntoa(unsigned long address);
int WSAGetLastError(void);
#define WSAGetLastError WSAGetLastError
int GetWindowTextLengthA(HWND wnd);
HWND FindWindowA(LPCSTR cls, LPCSTR title);
HWND FindWindowExA(HWND parent, HWND after, LPCSTR cls, LPCSTR title);
int LoadStringA(HINSTANCE inst, UINT id, LPSTR buffer, int size);

/* ---------- CRT extensions used by the MSVC-era code ---------- */
#ifndef stricmp
#define stricmp strcasecmp
#endif
#ifndef strnicmp
#define strnicmp strncasecmp
#endif
#ifndef strcmpi
#define strcmpi strcasecmp
#endif
#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef _strdup
#define _strdup strdup
#endif
#ifndef _itoa
#define _itoa(value, buffer, radix) snprintf((buffer), 34, (radix) == 16 ? "%x" : "%d", (value))
#endif
int _controlfp(int new_flags, int mask);
int _controlfp_s(unsigned int *current, unsigned int new_flags, unsigned int mask);
int _control87(unsigned int new_flags, unsigned int mask);
errno_t freopen_s(FILE **stream, const char *path, const char *mode, FILE *old);
errno_t fopen_s(FILE **stream, const char *path, const char *mode);
int filelength(int fd);
char *_fullpath(char *buffer, const char *path, size_t size);
int _open(const char *path, int flags, ...);
int _close(int fd);
int _read(int fd, void *buffer, unsigned int count);
int _write(int fd, const void *buffer, unsigned int count);
long _lseek(int fd, long offset, int origin);
int _unlink(const char *path);

/* sockets: the engine's netsocket_posix.cpp is used on this platform, so only the
 * identifiers that leak into shared headers need to exist. */
typedef int SOCKET;
#define AF_INET 2
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define INADDR_ANY 0
#define INADDR_BROADCAST 0xFFFFFFFFu
#define htons(x) (unsigned short)((((x) & 0xff) << 8) | (((x) >> 8) & 0xff))
#define ntohs(x) htons(x)
#define htonl(x) (unsigned int)((((x) & 0xffu) << 24) | (((x) & 0xff00u) << 8) | (((x) >> 8) & 0xff00u) | (((x) >> 24) & 0xffu))
#define ntohl(x) htonl(x)
