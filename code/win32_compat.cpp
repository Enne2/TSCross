/*
 * win32_compat.cpp - POSIX/SDL implementations behind win32_compat.h.
 *
 * Used only by the native (non-Windows) build. The Windows build never compiles this
 * file: CMake lists it in the source set under a platform condition.
 */
#include "compat/win32_compat.h"

#include <cerrno>
#include <cstdarg>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>

#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/timeb.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <cwctype>

#include "dbgprint.h"

#define COMPAT_WARN_ONCE(text) do { \
	static bool compat_warned = false; \
	if (!compat_warned) { compat_warned = true; std::fprintf(stderr, "[win32_compat] %s\n", text); } \
} while (0)

static HWND g_capture_window = nullptr;

/* ------------------------------------------------------------------ errors */
DWORD g_win32_compat_last_error = 0;
DWORD GetLastError(void) { return g_win32_compat_last_error; }
void SetLastError(DWORD err) { g_win32_compat_last_error = err; }

/* ------------------------------------------------------------------ handles */
enum Compat_Kind { CK_FILE = 0x46494c45, CK_FIND = 0x46494e44, CK_THREAD = 0x54485244, CK_EVENT = 0x45564e54, CK_MUTEX = 0x4d555458, CK_DUMMY = 0x44554d59 };

struct Compat_Handle
{
	DWORD kind;
	int fd;
	DIR *dir;
	char pattern[512];
	pthread_t thread;
	pthread_mutex_t mutex;
	pthread_cond_t cond;
	int manual_reset;
	int signaled;
	char name[512];
	LONG font_height;
	// DIB section record: CreateDIBSection fills this, GetObjectA answers from it.
	LONG dib_width = 0;
	LONG dib_height = 0;
	int dib_bpp = 0;
	size_t dib_row_bytes = 0;
	BITMAPINFOHEADER dib_header {};
	void *dib_bits = nullptr;
};

static Compat_Handle *As_Handle(HANDLE h, DWORD kind)
{
	if (h == nullptr) return nullptr;
	auto *c = static_cast<Compat_Handle *>(h);
	if (c->kind != kind) return nullptr;
	return c;
}

static HANDLE Std_Handle(int which)
{
	static Compat_Handle in{ CK_FILE, 0, nullptr, {}, 0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 1 };
	static Compat_Handle out{ CK_FILE, 1, nullptr, {}, 0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 1 };
	static Compat_Handle err{ CK_FILE, 2, nullptr, {}, 0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 1 };
	if (which == 0) return &in;
	if (which == 1) return &out;
	return &err;
}

HANDLE GetStdHandle(DWORD which)
{
	switch (which) {
		case STD_INPUT_HANDLE: return Std_Handle(0);
		case STD_OUTPUT_HANDLE: return Std_Handle(1);
		case STD_ERROR_HANDLE: return Std_Handle(2);
		default: return nullptr;
	}
}

/* ------------------------------------------------------------------- files */
static DWORD Attributes_Of(const struct stat &st)
{
	if (S_ISDIR(st.st_mode)) return FILE_ATTRIBUTE_DIRECTORY;
	DWORD a = FILE_ATTRIBUTE_NORMAL;
	if ((st.st_mode & S_IWUSR) == 0) a |= FILE_ATTRIBUTE_READONLY;
	return a;
}

static FILETIME Filetime_Of(const struct timespec &when)
{
	const uint64_t ticks = (uint64_t)(when.tv_sec + 11644473600LL) * 10000000ull + (uint64_t)when.tv_nsec / 100;
	FILETIME result;
	result.dwLowDateTime = (DWORD)(ticks & 0xffffffffu);
	result.dwHighDateTime = (DWORD)(ticks >> 32);
	return result;
}

static void Fill_Find_Data(WIN32_FIND_DATAA *data, const char *name, const struct stat *st)
{
	std::memset(data, 0, sizeof(*data));
	data->dwFileAttributes = st != nullptr ? Attributes_Of(*st) : FILE_ATTRIBUTE_NORMAL;
	if (st != nullptr) {
		data->ftCreationTime = Filetime_Of(st->st_ctim);
		data->ftLastWriteTime = Filetime_Of(st->st_mtim);
		data->ftLastAccessTime = Filetime_Of(st->st_atim);
	}
	if (st != nullptr) {
		data->nFileSizeLow = (DWORD)(st->st_size & 0xffffffffu);
		data->nFileSizeHigh = (DWORD)((uint64_t)st->st_size >> 32);
	}
	std::snprintf(data->cFileName, sizeof(data->cFileName), "%s", name);
}

HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD, SECURITY_ATTRIBUTES *, DWORD creation, DWORD, HANDLE)
{
	if (name == nullptr) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }

	int flags = 0;
	const bool want_write = (access & (GENERIC_WRITE)) != 0;
	const bool want_read = (access & GENERIC_READ) != 0;

	switch (creation) {
		case CREATE_NEW: flags = O_CREAT | O_EXCL | (want_write ? O_RDWR : O_RDONLY); break;
		case CREATE_ALWAYS: flags = O_CREAT | O_TRUNC | (want_write ? O_RDWR : O_RDONLY); break;
		case OPEN_ALWAYS: flags = O_CREAT | (want_write ? O_RDWR : O_RDONLY); break;
		case TRUNCATE_EXISTING: flags = O_TRUNC | (want_write ? O_RDWR : O_RDONLY); break;
		case OPEN_EXISTING:
		default: flags = want_write ? O_RDWR : (want_read ? O_RDONLY : O_RDONLY); break;
	}

	const int fd = ::open(name, flags, 0666);
	if (fd < 0) {
		SetLastError(errno == ENOENT ? ERROR_FILE_NOT_FOUND : ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}

	auto *h = new Compat_Handle();
	h->kind = CK_FILE;
	h->fd = fd;
	pthread_mutex_init(&h->mutex, nullptr);
	pthread_cond_init(&h->cond, nullptr);
	return h;
}

HANDLE CreateFileW(LPCWSTR name, DWORD access, DWORD share, SECURITY_ATTRIBUTES *sa, DWORD creation, DWORD flags, HANDLE tmpl)
{
	char buffer[1024];
	std::snprintf(buffer, sizeof(buffer), "%ls", name != nullptr ? name : L"");
	return CreateFileA(buffer, access, share, sa, creation, flags, tmpl);
}

BOOL ReadFile(HANDLE h, LPVOID buf, DWORD to_read, DWORD *read, void *)
{
	auto *c = As_Handle(h, CK_FILE);
	if (c == nullptr) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
	const ssize_t got = ::read(c->fd, buf, to_read);
	if (got < 0) return FALSE;
	if (read != nullptr) *read = (DWORD)got;
	return TRUE;
}

BOOL WriteFile(HANDLE h, const void *buf, DWORD to_write, DWORD *written, void *)
{
	auto *c = As_Handle(h, CK_FILE);
	if (c == nullptr) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
	DWORD total = 0;
	while (total < to_write) {
		const ssize_t put = ::write(c->fd, static_cast<const char *>(buf) + total, to_write - total);
		if (put <= 0) { if (written != nullptr) *written = total; return FALSE; }
		total += (DWORD)put;
	}
	if (written != nullptr) *written = total;
	return TRUE;
}

BOOL CloseHandle(HANDLE h)
{
	if (h == nullptr || h == INVALID_HANDLE_VALUE) return FALSE;
	auto *c = static_cast<Compat_Handle *>(h);
	if (c->kind == CK_FILE && c->fd > 2) ::close(c->fd);
	if (c->kind == CK_FIND && c->dir != nullptr) ::closedir(c->dir);
	if (c->kind == CK_MUTEX && c->fd >= 0) { ::flock(c->fd, LOCK_UN); ::close(c->fd); }
	if (c->kind != CK_DUMMY) { pthread_mutex_destroy(&c->mutex); pthread_cond_destroy(&c->cond); }
	if (c->kind != CK_DUMMY) delete c;
	return TRUE;
}

DWORD SetFilePointer(HANDLE h, LONG distance, LONG *high, DWORD method)
{
	auto *c = As_Handle(h, CK_FILE);
	if (c == nullptr) return INVALID_SET_FILE_POINTER;
	int whence = SEEK_SET;
	if (method == FILE_CURRENT) whence = SEEK_CUR;
	if (method == FILE_END) whence = SEEK_END;
	int64_t offset = distance;
	if (high != nullptr) offset |= ((int64_t)*high) << 32;
	const off_t pos = ::lseek(c->fd, offset, whence);
	if (pos < 0) return INVALID_SET_FILE_POINTER;
	if (high != nullptr) *high = (LONG)((uint64_t)pos >> 32);
	return (DWORD)((uint64_t)pos & 0xffffffffu);
}

BOOL SetEndOfFile(HANDLE h)
{
	auto *c = As_Handle(h, CK_FILE);
	if (c == nullptr) return FALSE;
	const off_t pos = ::lseek(c->fd, 0, SEEK_CUR);
	return ::ftruncate(c->fd, pos) == 0;
}

BOOL FlushFileBuffers(HANDLE h)
{
	auto *c = As_Handle(h, CK_FILE);
	if (c == nullptr) return FALSE;
	return ::fsync(c->fd) == 0;
}

DWORD GetFileSize(HANDLE h, DWORD *high)
{
	auto *c = As_Handle(h, CK_FILE);
	struct stat st {};
	if (c == nullptr || ::fstat(c->fd, &st) != 0) return INVALID_FILE_SIZE;
	if (high != nullptr) *high = (DWORD)((uint64_t)st.st_size >> 32);
	return (DWORD)((uint64_t)st.st_size & 0xffffffffu);
}

BOOL GetFileSizeEx(HANDLE h, LARGE_INTEGER *size)
{
	DWORD high = 0;
	const DWORD low = GetFileSize(h, &high);
	if (low == INVALID_FILE_SIZE) return FALSE;
	if (size != nullptr) { size->LowPart = low; size->HighPart = (LONG)high; }
	return TRUE;
}

DWORD GetFileAttributesA(LPCSTR name)
{
	struct stat st {};
	if (name == nullptr || ::stat(name, &st) != 0) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_FILE_ATTRIBUTES; }
	return Attributes_Of(st);
}

DWORD GetFileAttributesW(LPCWSTR name)
{
	char buffer[1024];
	std::snprintf(buffer, sizeof(buffer), "%ls", name != nullptr ? name : L"");
	return GetFileAttributesA(buffer);
}

BOOL GetFileAttributesExA(LPCSTR name, DWORD, WIN32_FILE_ATTRIBUTE_DATA *data)
{
	struct stat st {};
	if (name == nullptr || data == nullptr || ::stat(name, &st) != 0) {
		SetLastError(ERROR_FILE_NOT_FOUND);
		return FALSE;
	}
	std::memset(data, 0, sizeof(*data));
	data->dwFileAttributes = Attributes_Of(st);
	data->ftCreationTime = Filetime_Of(st.st_ctim);
	data->ftLastAccessTime = Filetime_Of(st.st_atim);
	data->ftLastWriteTime = Filetime_Of(st.st_mtim);
	data->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
	data->nFileSizeLow = (DWORD)(st.st_size & 0xffffffffu);
	return TRUE;
}

BOOL SetFileAttributesA(LPCSTR, DWORD) { return TRUE; }

BOOL CreateDirectoryA(LPCSTR path, SECURITY_ATTRIBUTES *)
{
	if (::mkdir(path, 0777) == 0) return TRUE;
	SetLastError(ERROR_ALREADY_EXISTS);
	return FALSE;
}

BOOL RemoveDirectoryA(LPCSTR path) { return ::rmdir(path) == 0; }
BOOL DeleteFileA(LPCSTR path) { return ::unlink(path) == 0; }
BOOL DeleteFileW(LPCWSTR path)
{
	char buffer[1024];
	std::snprintf(buffer, sizeof(buffer), "%ls", path != nullptr ? path : L"");
	return DeleteFileA(buffer);
}
BOOL MoveFileA(LPCSTR from, LPCSTR to) { return ::rename(from, to) == 0; }
BOOL MoveFileExA(LPCSTR from, LPCSTR to, DWORD) { return ::rename(from, to) == 0; }

BOOL CopyFileA(LPCSTR from, LPCSTR to, BOOL fail_if_exists)
{
	if (fail_if_exists && ::access(to, F_OK) == 0) return FALSE;
	FILE *in = std::fopen(from, "rb");
	if (in == nullptr) return FALSE;
	FILE *out = std::fopen(to, "wb");
	if (out == nullptr) { std::fclose(in); return FALSE; }
	char buffer[64 * 1024];
	size_t got = 0;
	while ((got = std::fread(buffer, 1, sizeof(buffer), in)) > 0) std::fwrite(buffer, 1, got, out);
	std::fclose(in);
	std::fclose(out);
	return TRUE;
}

HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data)
{
	if (pattern == nullptr) return INVALID_HANDLE_VALUE;

	char dir_path[512];
	std::snprintf(dir_path, sizeof(dir_path), "%s", pattern);
	char *slash = std::strrchr(dir_path, '/');
	const char *name_pattern = pattern;
	if (slash != nullptr) {
		*slash = '\0';
		name_pattern = slash + 1;
	} else {
		std::snprintf(dir_path, sizeof(dir_path), ".");
	}

	DIR *dir = ::opendir(dir_path);
	if (dir == nullptr) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE_VALUE; }

	auto *h = new Compat_Handle();
	h->kind = CK_FIND;
	h->dir = dir;
	std::snprintf(h->name, sizeof(h->name), "%s", dir_path);
	std::snprintf(h->pattern, sizeof(h->pattern), "%s", name_pattern);
	pthread_mutex_init(&h->mutex, nullptr);
	pthread_cond_init(&h->cond, nullptr);

	if (!FindNextFileA(h, data)) { FindClose(h); return INVALID_HANDLE_VALUE; }
	return h;
}

BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *data)
{
	auto *c = As_Handle(h, CK_FIND);
	if (c == nullptr || data == nullptr) return FALSE;

	struct dirent *entry = nullptr;
	while ((entry = ::readdir(c->dir)) != nullptr) {
		if (::fnmatch(c->pattern, entry->d_name, FNM_CASEFOLD) != 0) continue;
		char full[1024];
		std::snprintf(full, sizeof(full), "%s/%s", c->name, entry->d_name);
		struct stat st {};
		::stat(full, &st);
		Fill_Find_Data(data, entry->d_name, &st);
		return TRUE;
	}
	SetLastError(ERROR_NO_MORE_FILES);
	return FALSE;
}

BOOL FindClose(HANDLE h)
{
	auto *c = As_Handle(h, CK_FIND);
	if (c == nullptr) return FALSE;
	if (c->dir != nullptr) ::closedir(c->dir);
	pthread_mutex_destroy(&c->mutex);
	pthread_cond_destroy(&c->cond);
	delete c;
	return TRUE;
}

DWORD GetCurrentDirectoryA(DWORD size, LPSTR buffer)
{
	if (::getcwd(buffer, size) == nullptr) return 0;
	return (DWORD)std::strlen(buffer);
}

BOOL SetCurrentDirectoryA(LPCSTR path) { return ::chdir(path) == 0; }

DWORD GetFullPathNameA(LPCSTR name, DWORD size, LPSTR buffer, LPSTR *file_part)
{
	if (name == nullptr) return 0;
	if (name[0] == '/') std::snprintf(buffer, size, "%s", name);
	else {
		char cwd[512];
		if (::getcwd(cwd, sizeof(cwd)) == nullptr) return 0;
		std::snprintf(buffer, size, "%s/%s", cwd, name);
	}
	if (file_part != nullptr) {
		char *slash = std::strrchr(buffer, '/');
		*file_part = slash != nullptr ? slash + 1 : buffer;
	}
	return (DWORD)std::strlen(buffer);
}

DWORD GetTempPathA(DWORD size, LPSTR buffer)
{
	const char *tmp = std::getenv("TMPDIR");
	if (tmp == nullptr) tmp = "/tmp";
	std::snprintf(buffer, size, "%s/", tmp);
	return (DWORD)std::strlen(buffer);
}

BOOL GetDiskFreeSpaceExA(LPCSTR dir, ULARGE_INTEGER *avail, ULARGE_INTEGER *total, ULARGE_INTEGER *free_total)
{
	struct statvfs info {};
	if (::statvfs(dir != nullptr && dir[0] != '\0' ? dir : ".", &info) != 0) {
		SetLastError(ERROR_PATH_NOT_FOUND);
		return FALSE;
	}
	const uint64_t unit = (uint64_t)info.f_frsize;
	const uint64_t free_bytes = (uint64_t)info.f_bfree * unit;
	const uint64_t available_bytes = (uint64_t)info.f_bavail * unit;
	if (avail != nullptr) avail->QuadPart = available_bytes;
	if (total != nullptr) total->QuadPart = (uint64_t)info.f_blocks * unit;
	if (free_total != nullptr) free_total->QuadPart = free_bytes;
	return TRUE;
}

UINT GetDriveTypeA(LPCSTR) { return 3 /* DRIVE_FIXED */; }
DWORD GetLogicalDrives(void) { return 1; }

/* ------------------------------------------------------------------ threads */
struct Thread_Start { THREAD_START_ROUTINE fn; LPVOID param; };

static void *Thread_Trampoline(void *raw)
{
	auto *start = static_cast<Thread_Start *>(raw);
	start->fn(start->param);
	delete start;
	return nullptr;
}

HANDLE CreateThread(SECURITY_ATTRIBUTES *, SIZE_T stack, THREAD_START_ROUTINE fn, LPVOID param, DWORD, DWORD *id)
{
	auto *h = new Compat_Handle();
	h->kind = CK_THREAD;
	pthread_mutex_init(&h->mutex, nullptr);
	pthread_cond_init(&h->cond, nullptr);

	/* The engine's stack sizes assume a Windows main thread stack; give the guest
	 * threads at least that much. */
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	if (stack > 0) pthread_attr_setstacksize(&attr, stack < 1024 * 1024 ? 1024 * 1024 : stack);

	auto *start = new Thread_Start{ fn, param };
	if (pthread_create(&h->thread, &attr, Thread_Trampoline, start) != 0) {
		pthread_attr_destroy(&attr);
		delete start;
		delete h;
		return nullptr;
	}
	pthread_attr_destroy(&attr);
	if (id != nullptr) *id = (DWORD)(uintptr_t)h->thread;
	return h;
}

BOOL SetThreadPriority(HANDLE, int) { return TRUE; }
DWORD GetCurrentThreadId(void) { return (DWORD)(uintptr_t)pthread_self(); }
DWORD GetCurrentProcessId(void) { return (DWORD)::getpid(); }
HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
HANDLE GetCurrentThread(void) { return (HANDLE)(intptr_t)-2; }

void Sleep(DWORD ms)
{
	struct timespec ts {};
	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (long)(ms % 1000) * 1000000L;
	::nanosleep(&ts, nullptr);
}

/* --------------------------------------------------------------------- time */
int ftime(struct timeb *tb)
{
	if (tb == nullptr) { errno = EFAULT; return -1; }
	struct timespec ts {};
	if (::clock_gettime(CLOCK_REALTIME, &ts) != 0) return -1;
	tb->time = (time_t)ts.tv_sec;
	tb->millitm = (unsigned short)(ts.tv_nsec / 1000000);
	struct tm value {};
	const time_t now = ts.tv_sec;
	::localtime_r(&now, &value);
	tb->timezone = (short)(-value.tm_gmtoff / 60);
	tb->dstflag = (short)value.tm_isdst;
	return 0;
}

static int64_t Now_Microseconds(void)
{
	struct timespec ts {};
	::clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static int64_t Start_Microseconds = Now_Microseconds();

DWORD GetTickCount(void) { return (DWORD)((Now_Microseconds() - Start_Microseconds) / 1000); }
ULONGLONG GetTickCount64(void) { return (ULONGLONG)((Now_Microseconds() - Start_Microseconds) / 1000); }
DWORD timeGetTime(void) { return GetTickCount(); }
UINT timeBeginPeriod(UINT) { return 0; }
UINT timeEndPeriod(UINT) { return 0; }

BOOL QueryPerformanceCounter(LARGE_INTEGER *value)
{
	if (value != nullptr) value->QuadPart = Now_Microseconds();
	return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER *value)
{
	if (value != nullptr) value->QuadPart = 1000000;
	return TRUE;
}

static void Fill_SystemTime(const struct tm &tm, SYSTEMTIME *st)
{
	st->wYear = (WORD)(tm.tm_year + 1900);
	st->wMonth = (WORD)(tm.tm_mon + 1);
	st->wDayOfWeek = (WORD)tm.tm_wday;
	st->wDay = (WORD)tm.tm_mday;
	st->wHour = (WORD)tm.tm_hour;
	st->wMinute = (WORD)tm.tm_min;
	st->wSecond = (WORD)tm.tm_sec;
	st->wMilliseconds = 0;
}

void GetLocalTime(SYSTEMTIME *st)
{
	const time_t now = ::time(nullptr);
	struct tm tm {};
	::localtime_r(&now, &tm);
	Fill_SystemTime(tm, st);
}

void GetSystemTime(SYSTEMTIME *st)
{
	const time_t now = ::time(nullptr);
	struct tm tm {};
	::gmtime_r(&now, &tm);
	Fill_SystemTime(tm, st);
}

BOOL SystemTimeToFileTime(const SYSTEMTIME *st, FILETIME *ft)
{
	if (st == nullptr || ft == nullptr) return FALSE;
	struct tm tm {};
	tm.tm_year = st->wYear - 1900;
	tm.tm_mon = st->wMonth - 1;
	tm.tm_mday = st->wDay;
	tm.tm_hour = st->wHour;
	tm.tm_min = st->wMinute;
	tm.tm_sec = st->wSecond;
	const time_t t = ::timegm(&tm);
	const uint64_t ticks = ((uint64_t)t + 11644473600ull) * 10000000ull;
	ft->dwLowDateTime = (DWORD)(ticks & 0xffffffffu);
	ft->dwHighDateTime = (DWORD)(ticks >> 32);
	return TRUE;
}

BOOL FileTimeToSystemTime(const FILETIME *ft, SYSTEMTIME *st)
{
	if (ft == nullptr || st == nullptr) return FALSE;
	const uint64_t ticks = ((uint64_t)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
	const time_t t = (time_t)(ticks / 10000000ull) - 11644473600ll;
	struct tm tm {};
	::gmtime_r(&t, &tm);
	Fill_SystemTime(tm, st);
	return TRUE;
}

void GetSystemTimeAsFileTime(FILETIME *ft)
{
	struct timespec ts {};
	::clock_gettime(CLOCK_REALTIME, &ts);
	const uint64_t ticks = ((uint64_t)ts.tv_sec + 11644473600ull) * 10000000ull + (uint64_t)(ts.tv_nsec / 100);
	ft->dwLowDateTime = (DWORD)(ticks & 0xffffffffu);
	ft->dwHighDateTime = (DWORD)(ticks >> 32);
}

/* ------------------------------------------------------------------- events */
HANDLE CreateEventA(SECURITY_ATTRIBUTES *, BOOL manual_reset, BOOL initial, LPCSTR)
{
	auto *h = new Compat_Handle();
	h->kind = CK_EVENT;
	h->manual_reset = manual_reset;
	h->signaled = initial;
	pthread_mutex_init(&h->mutex, nullptr);
	pthread_cond_init(&h->cond, nullptr);
	return h;
}

BOOL SetEvent(HANDLE h)
{
	auto *c = As_Handle(h, CK_EVENT);
	if (c == nullptr) return FALSE;
	pthread_mutex_lock(&c->mutex);
	c->signaled = 1;
	pthread_cond_broadcast(&c->cond);
	pthread_mutex_unlock(&c->mutex);
	return TRUE;
}

BOOL ResetEvent(HANDLE h)
{
	auto *c = As_Handle(h, CK_EVENT);
	if (c == nullptr) return FALSE;
	pthread_mutex_lock(&c->mutex);
	c->signaled = 0;
	pthread_mutex_unlock(&c->mutex);
	return TRUE;
}

static void Mutex_Path(char *buffer, size_t size, LPCSTR name)
{
	char part[256];
	size_t used = 0;
	const char *source = name != nullptr ? name : "default";
	for (const char *p = source; *p != '\0' && used + 1 < sizeof(part); ++p) {
		const unsigned char ch = (unsigned char)*p;
		part[used++] = (std::isalnum(ch) || ch == '-' || ch == '_' || ch == '.') ? (char)ch : '_';
	}
	part[used] = '\0';
	std::snprintf(buffer, size, "/tmp/opents-mutex-%s.lock", part);
}

static HANDLE Mutex_Handle(int fd, const char *path)
{
	auto *h = new Compat_Handle();
	h->kind = CK_MUTEX;
	h->fd = fd;
	std::snprintf(h->name, sizeof(h->name), "%s", path);
	pthread_mutex_init(&h->mutex, nullptr);
	pthread_cond_init(&h->cond, nullptr);
	return h;
}

HANDLE CreateMutexA(SECURITY_ATTRIBUTES *, BOOL initial, LPCSTR name)
{
	char path[512];
	Mutex_Path(path, sizeof(path), name);
	const int fd = ::open(path, O_CREAT | O_RDWR, 0666);
	if (fd < 0) { SetLastError(ERROR_ACCESS_DENIED); return nullptr; }
	HANDLE result = Mutex_Handle(fd, path);
	if (::flock(fd, LOCK_EX | LOCK_NB) != 0) SetLastError(ERROR_ALREADY_EXISTS);
	else if (!initial) ::flock(fd, LOCK_UN);
	return result;
}

HANDLE OpenMutexA(DWORD, BOOL, LPCSTR name)
{
	char path[512];
	Mutex_Path(path, sizeof(path), name);
	const int fd = ::open(path, O_RDWR);
	if (fd < 0) { SetLastError(ERROR_FILE_NOT_FOUND); return nullptr; }
	if (::flock(fd, LOCK_EX | LOCK_NB) == 0) ::flock(fd, LOCK_UN);
	return Mutex_Handle(fd, path);
}

DWORD WaitForSingleObject(HANDLE h, DWORD ms)
{
	if (h == nullptr) return WAIT_FAILED;

	auto *c = static_cast<Compat_Handle *>(h);
	if (c->kind == CK_MUTEX) {
		struct timespec deadline {};
		if (ms != INFINITE) {
			::clock_gettime(CLOCK_MONOTONIC, &deadline);
			deadline.tv_sec += ms / 1000;
			deadline.tv_nsec += (long)(ms % 1000) * 1000000L;
			if (deadline.tv_nsec >= 1000000000L) { ++deadline.tv_sec; deadline.tv_nsec -= 1000000000L; }
		}
		while (::flock(c->fd, LOCK_EX | LOCK_NB) != 0) {
			if (ms != INFINITE) {
				struct timespec now {};
				::clock_gettime(CLOCK_MONOTONIC, &now);
				if (now.tv_sec > deadline.tv_sec || (now.tv_sec == deadline.tv_sec && now.tv_nsec >= deadline.tv_nsec)) return WAIT_TIMEOUT;
			}
			Sleep(5);
		}
		return WAIT_OBJECT_0;
	}
	if (c->kind == CK_THREAD) {
		if (ms == INFINITE) { pthread_join(c->thread, nullptr); return WAIT_OBJECT_0; }
		/* No portable timed join; poll. */
		const DWORD step = 5;
		DWORD waited = 0;
		while (waited < ms) {
			Sleep(step);
			waited += step;
		}
		return WAIT_TIMEOUT;
	}
	if (c->kind != CK_EVENT) return WAIT_OBJECT_0;

	struct timespec deadline {};
	::clock_gettime(CLOCK_REALTIME, &deadline);
	deadline.tv_sec += ms / 1000;
	deadline.tv_nsec += (long)(ms % 1000) * 1000000L;
	if (deadline.tv_nsec >= 1000000000L) { deadline.tv_sec += 1; deadline.tv_nsec -= 1000000000L; }

	pthread_mutex_lock(&c->mutex);
	while (c->signaled == 0) {
		const int rc = (ms == INFINITE) ? pthread_cond_wait(&c->cond, &c->mutex)
		                                : pthread_cond_timedwait(&c->cond, &c->mutex, &deadline);
		if (rc == ETIMEDOUT) { pthread_mutex_unlock(&c->mutex); return WAIT_TIMEOUT; }
	}
	if (!c->manual_reset) c->signaled = 0;
	pthread_mutex_unlock(&c->mutex);
	return WAIT_OBJECT_0;
}

DWORD WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL, DWORD ms)
{
	for (DWORD i = 0; i < count; ++i) {
		if (WaitForSingleObject(handles[i], ms) == WAIT_OBJECT_0) return WAIT_OBJECT_0 + i;
	}
	return WAIT_TIMEOUT;
}

void InitializeCriticalSection(CRITICAL_SECTION *cs)
{
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&cs->Mutex, &attr);
	pthread_mutexattr_destroy(&attr);
	cs->Initialized = 1;
}

void EnterCriticalSection(CRITICAL_SECTION *cs)
{
	if (cs->Initialized == 0) InitializeCriticalSection(cs);
	pthread_mutex_lock(&cs->Mutex);
}

BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs)
{
	if (cs->Initialized == 0) InitializeCriticalSection(cs);
	return pthread_mutex_trylock(&cs->Mutex) == 0;
}

void LeaveCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_unlock(&cs->Mutex); }

void DeleteCriticalSection(CRITICAL_SECTION *cs)
{
	pthread_mutex_destroy(&cs->Mutex);
	cs->Initialized = 0;
}

/* -------------------------------------------------------------- module/args */
static char g_command_line[4096] = { 0 };
static char g_exe_path[1024] = { 0 };

extern "C" void Opents_Compat_Set_Argv(int argc, char **argv)
{
	// The engine reads its options back from the command line, so an argument that
	// contains a space has to survive the round trip: quote it the way the Win32
	// parser expects, with backslashes before a quote doubled.
	size_t used = 0;
	for (int i = 0; i < argc && used + 1 < sizeof(g_command_line); ++i) {
		const char * arg = argv[i];
		const bool needs_quotes = std::strpbrk(arg, " \t") != nullptr;

		if (i > 0 && used + 1 < sizeof(g_command_line)) g_command_line[used++] = ' ';
		if (needs_quotes && used + 1 < sizeof(g_command_line)) g_command_line[used++] = '"';

		for (const char * p = arg; *p != '\0' && used + 2 < sizeof(g_command_line); ++p) {
			if (*p == '"') {
				if (used + 2 < sizeof(g_command_line)) g_command_line[used++] = '\\';
			}
			g_command_line[used++] = *p;
		}
		if (needs_quotes && used + 1 < sizeof(g_command_line)) g_command_line[used++] = '"';
	}
	g_command_line[used] = '\0';
	const ssize_t len = ::readlink("/proc/self/exe", g_exe_path, sizeof(g_exe_path) - 1);
	if (len > 0) g_exe_path[len] = '\0';
}

LPSTR GetCommandLineA(void) { return g_command_line; }
LPWSTR GetCommandLineW(void)
{
	static wchar_t wide[4096];
	std::mbstowcs(wide, g_command_line, 4096);
	return wide;
}

/* ------------------------------------------- PE resource-only library data */
namespace {

constexpr size_t NO_OFFSET = (size_t)-1;

struct Pe_Section
{
	uint32_t virtual_address;
	uint32_t virtual_size;
	uint32_t raw_size;
	uint32_t raw_offset;
};

struct Compat_Library
{
	std::vector<uint8_t> bytes;
	std::string path;
	uint32_t resource_rva = 0;
	uint32_t resource_size = 0;
	uint32_t size_of_headers = 0;
	std::vector<Pe_Section> sections;
};

std::vector<Compat_Library *> g_libraries;

Compat_Library *As_Library(HMODULE module)
{
	for (Compat_Library *lib : g_libraries) {
		if ((HMODULE)lib == module) return lib;
	}
	return nullptr;
}

uint16_t Le_U16(void const *data)
{
	uint8_t const *bytes = (uint8_t const *)data;
	return (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
}

uint32_t Le_U32(void const *data)
{
	uint8_t const *bytes = (uint8_t const *)data;
	return bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

bool In_Bounds(Compat_Library const &lib, size_t offset, size_t length)
{
	return offset <= lib.bytes.size() && length <= lib.bytes.size() - offset;
}

size_t Rva_Offset(Compat_Library const &lib, uint32_t rva, uint32_t length)
{
	if (length == 0) length = 1;
	if (rva < lib.size_of_headers && In_Bounds(lib, rva, length)) return rva;

	for (Pe_Section const &section : lib.sections) {
		uint32_t span = std::max(section.virtual_size, section.raw_size);
		if (rva < section.virtual_address || rva - section.virtual_address >= span) continue;
		uint32_t delta = rva - section.virtual_address;
		if (delta > section.raw_size || length > section.raw_size - delta) break;
		size_t offset = (size_t)section.raw_offset + delta;
		return In_Bounds(lib, offset, length) ? offset : NO_OFFSET;
	}
	return NO_OFFSET;
}

bool Read_Rva(Compat_Library const &lib, uint32_t rva, void *destination, size_t length)
{
	size_t offset = Rva_Offset(lib, rva, (uint32_t)length);
	if (offset == NO_OFFSET) return false;
	std::memcpy(destination, lib.bytes.data() + offset, length);
	return true;
}

bool Parse_Pe(Compat_Library &lib)
{
	std::vector<uint8_t> const &bytes = lib.bytes;
	if (bytes.size() < 0x40 || bytes[0] != 'M' || bytes[1] != 'Z') return false;

	uint32_t const pe = Le_U32(bytes.data() + 0x3c);
	if (!In_Bounds(lib, pe, 24) || std::memcmp(bytes.data() + pe, "PE\0\0", 4) != 0) return false;

	uint16_t const section_count = Le_U16(bytes.data() + pe + 6);
	uint16_t const optional_size = Le_U16(bytes.data() + pe + 20);
	size_t const optional = (size_t)pe + 24;
	if (!In_Bounds(lib, optional, optional_size) || optional_size < 64) return false;

	uint16_t const magic = Le_U16(bytes.data() + optional);
	size_t directories, directory_count_field;
	if (magic == 0x10b) { directories = 96; directory_count_field = 92; }
	else if (magic == 0x20b) { directories = 112; directory_count_field = 108; }
	else return false;
	if (optional_size < directories + 3 * 8) return false;
	if (Le_U32(bytes.data() + optional + directory_count_field) < 3) return false;

	lib.size_of_headers = Le_U32(bytes.data() + optional + 60);
	lib.resource_rva = Le_U32(bytes.data() + optional + directories + 16);
	lib.resource_size = Le_U32(bytes.data() + optional + directories + 20);

	size_t const sections = optional + optional_size;
	if (!In_Bounds(lib, sections, (size_t)section_count * 40)) return false;
	for (uint16_t i = 0; i < section_count; ++i) {
		uint8_t const *header = bytes.data() + sections + (size_t)i * 40;
		Pe_Section section;
		section.virtual_size = Le_U32(header + 8);
		section.virtual_address = Le_U32(header + 12);
		section.raw_size = Le_U32(header + 16);
		section.raw_offset = Le_U32(header + 20);
		lib.sections.push_back(section);
	}

	return lib.resource_rva != 0 && lib.resource_size != 0 &&
	       Rva_Offset(lib, lib.resource_rva, lib.resource_size) != NO_OFFSET;
}

bool Resource_Child(Compat_Library const &lib, uint32_t field, uint32_t &rva)
{
	uint64_t const value = (uint64_t)lib.resource_rva + (field & 0x7fffffffu);
	if (value > 0xffffffffull) return false;
	rva = (uint32_t)value;
	return true;
}

bool Resource_Find_Id(Compat_Library const &lib, uint32_t directory_rva, uint32_t id, uint32_t &child)
{
	uint8_t header[16];
	if (!Read_Rva(lib, directory_rva, header, sizeof(header))) return false;
	uint32_t const count = Le_U16(header + 12) + Le_U16(header + 14);
	for (uint32_t i = 0; i < count; ++i) {
		uint8_t entry[8];
		if (!Read_Rva(lib, directory_rva + 16 + i * 8, entry, sizeof(entry))) return false;
		if (Le_U32(entry) != id) continue;
		return Resource_Child(lib, Le_U32(entry + 4), child);
	}
	return false;
}

bool Resource_First_Id(Compat_Library const &lib, uint32_t directory_rva, uint32_t &child)
{
	uint8_t header[16];
	if (!Read_Rva(lib, directory_rva, header, sizeof(header))) return false;
	uint32_t const count = Le_U16(header + 12) + Le_U16(header + 14);
	uint32_t fallback = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint8_t entry[8];
		if (!Read_Rva(lib, directory_rva + 16 + i * 8, entry, sizeof(entry))) return false;
		uint32_t const id = Le_U32(entry);
		if ((id & 0x80000000u) != 0 || (Le_U32(entry + 4) & 0x80000000u) != 0) continue;
		if (id == 0x409) return Resource_Child(lib, Le_U32(entry + 4), child);
		if (fallback == 0) fallback = Le_U32(entry + 4);
	}
	return fallback != 0 && Resource_Child(lib, fallback, child);
}

void Append_Utf8(std::string &text, uint32_t codepoint)
{
	if (codepoint < 0x80) {
		text.push_back((char)codepoint);
	} else if (codepoint < 0x800) {
		text.push_back((char)(0xc0 | (codepoint >> 6)));
		text.push_back((char)(0x80 | (codepoint & 0x3f)));
	} else if (codepoint < 0x10000) {
		text.push_back((char)(0xe0 | (codepoint >> 12)));
		text.push_back((char)(0x80 | ((codepoint >> 6) & 0x3f)));
		text.push_back((char)(0x80 | (codepoint & 0x3f)));
	} else {
		text.push_back((char)(0xf0 | (codepoint >> 18)));
		text.push_back((char)(0x80 | ((codepoint >> 12) & 0x3f)));
		text.push_back((char)(0x80 | ((codepoint >> 6) & 0x3f)));
		text.push_back((char)(0x80 | (codepoint & 0x3f)));
	}
}

std::string Utf16_Utf8(uint8_t const *chars, uint32_t count)
{
	std::string text;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t codepoint = Le_U16(chars + i * 2);
		if (codepoint >= 0xd800 && codepoint <= 0xdbff && i + 1 < count) {
			uint32_t const low = Le_U16(chars + (i + 1) * 2);
			if (low >= 0xdc00 && low <= 0xdfff) {
				codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
				++i;
			}
		}
		Append_Utf8(text, codepoint >= 0xd800 && codepoint <= 0xdfff ? 0xfffd : codepoint);
	}
	return text;
}

std::string Wide_Utf8(LPCWSTR text)
{
	std::string result;
	if (text == nullptr) return result;
	for (LPCWSTR p = text; *p != L'\0'; ++p) {
		Append_Utf8(result, (uint32_t)*p);
	}
	return result;
}

std::wstring Utf8_Wide(std::string const &text)
{
	std::wstring result;
	for (size_t i = 0; i < text.size();) {
		uint8_t const lead = (uint8_t)text[i];
		uint32_t codepoint = lead;
		uint32_t extra = 0;
		if (lead >= 0xc0 && lead < 0xe0) { codepoint = lead & 0x1f; extra = 1; }
		else if (lead >= 0xe0 && lead < 0xf0) { codepoint = lead & 0x0f; extra = 2; }
		else if (lead >= 0xf0 && lead < 0xf8) { codepoint = lead & 0x07; extra = 3; }
		else if (lead >= 0x80) codepoint = 0xfffd;

		if (i + extra >= text.size()) { codepoint = 0xfffd; extra = 0; }
		for (uint32_t j = 1; j <= extra; ++j) {
			uint8_t const byte = (uint8_t)text[i + j];
			if ((byte & 0xc0) != 0x80) { codepoint = 0xfffd; break; }
			codepoint = (codepoint << 6) | (byte & 0x3f);
		}
		result.push_back((wchar_t)codepoint);
		i += extra + 1;
	}
	return result;
}

bool File_Readable(std::string const &path)
{
	FILE *file = std::fopen(path.c_str(), "rb");
	if (file == nullptr) return false;
	std::fclose(file);
	return true;
}

std::string Command_Line_Token(char const *&cursor)
{
	while (*cursor != '\0' && std::isspace((unsigned char)*cursor)) ++cursor;
	std::string token;
	bool quoted = false;
	while (*cursor != '\0' && (quoted || !std::isspace((unsigned char)*cursor))) {
		if (*cursor == '"') { quoted = !quoted; ++cursor; continue; }
		if (*cursor == '\\' && cursor[1] == '"') ++cursor;
		token.push_back(*cursor++);
	}
	return token;
}

std::string Data_Directory_Argument()
{
	char const *cursor = g_command_line;
	while (*cursor != '\0') {
		std::string const token = Command_Line_Token(cursor);
		if (token.empty()) break;
		if (token.compare(0, 9, "-DATADIR=") == 0) return token.substr(9);
	}
	return {};
}

std::string Find_Library_Path(std::string const &name)
{
	if (name.empty()) return {};
	if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos) {
		return File_Readable(name) ? name : std::string();
	}
	if (File_Readable(name)) return name;

	std::vector<std::string> folders;
	if (g_exe_path[0] != '\0') {
		std::string const exe(g_exe_path);
		size_t const slash = exe.find_last_of('/');
		if (slash != std::string::npos) folders.push_back(exe.substr(0, slash + 1));
	}
	std::string const data = Data_Directory_Argument();
	if (!data.empty()) folders.push_back(data + (data.back() == '/' || data.back() == '\\' ? "" : "/"));
	if (char const *env = std::getenv("OPENTS_DATA")) {
		if (*env != '\0') folders.push_back(std::string(env) + (env[std::strlen(env) - 1] == '/' ? "" : "/"));
	}

	for (std::string const &folder : folders) {
		std::string const candidate = folder + name;
		if (File_Readable(candidate)) return candidate;
	}
	return {};
}

} // namespace

/*
 * The engine treats the handle of the running module as the base address of its image and
 * reads a PE header there to measure it. A native build has no PE header, so the handle is
 * the base of this ELF mapping: readable, and its first bytes are not an MZ signature, which
 * makes the engine's probe fail closed instead of walking a pointer it was handed.
 */
static void *Own_Module_Base(void)
{
	static void *base = nullptr;
	if (base == nullptr) {
		Dl_info info;
		if (dladdr((void *)(uintptr_t)&Own_Module_Base, &info) != 0 && info.dli_fbase != nullptr) {
			base = info.dli_fbase;
		} else {
			base = (void *)(uintptr_t)&Own_Module_Base;
		}
	}
	return base;
}

HMODULE GetModuleHandleA(LPCSTR) { return (HMODULE)Own_Module_Base(); }
HMODULE GetModuleHandleW(LPCWSTR) { return (HMODULE)Own_Module_Base(); }

static char const *Module_Path(HMODULE module)
{
	Compat_Library const *lib = As_Library(module);
	if (lib != nullptr) return lib->path.c_str();
	if (g_exe_path[0] == '\0') std::snprintf(g_exe_path, sizeof(g_exe_path), "Game");
	return g_exe_path;
}

DWORD GetModuleFileNameA(HMODULE module, LPSTR buffer, DWORD size)
{
	if (buffer == nullptr || size == 0) return 0;
	std::snprintf(buffer, size, "%s", Module_Path(module));
	return (DWORD)std::strlen(buffer);
}

DWORD GetModuleFileNameW(HMODULE module, LPWSTR buffer, DWORD size)
{
	if (buffer == nullptr || size == 0) return 0;
	std::wstring const path = Utf8_Wide(Module_Path(module));
	DWORD const copied = (DWORD)std::min<size_t>(path.size(), size - 1);
	std::memcpy(buffer, path.data(), copied * sizeof(wchar_t));
	buffer[copied] = L'\0';
	return copied;
}

HMODULE LoadLibraryA(LPCSTR name)
{
	if (name == nullptr || *name == '\0') return nullptr;
	std::string const path = Find_Library_Path(name);
	if (path.empty()) { SetLastError(ERROR_FILE_NOT_FOUND); return nullptr; }

	FILE *file = std::fopen(path.c_str(), "rb");
	if (file == nullptr) { SetLastError(ERROR_FILE_NOT_FOUND); return nullptr; }
	if (std::fseek(file, 0, SEEK_END) != 0) { std::fclose(file); return nullptr; }
	long const length = std::ftell(file);
	if (length < 0 || length > 256 * 1024 * 1024) { std::fclose(file); return nullptr; }
	std::rewind(file);

	std::vector<uint8_t> bytes((size_t)length);
	if (bytes.size() != 0 && std::fread(bytes.data(), 1, bytes.size(), file) != bytes.size()) {
		std::fclose(file);
		return nullptr;
	}
	std::fclose(file);

	std::unique_ptr<Compat_Library> lib(new Compat_Library());
	lib->bytes = std::move(bytes);
	lib->path = path;
	if (!Parse_Pe(*lib)) return nullptr;

	HMODULE const handle = (HMODULE)lib.get();
	g_libraries.push_back(lib.release());
	return handle;
}

HMODULE LoadLibraryW(LPCWSTR name)
{
	std::string const narrowed = Wide_Utf8(name);
	if (narrowed.empty()) return nullptr;
	return LoadLibraryA(narrowed.c_str());
}
FARPROC GetProcAddress(HMODULE, LPCSTR) { return nullptr; }

BOOL FreeLibrary(HMODULE module)
{
	Compat_Library *lib = As_Library(module);
	if (lib == nullptr) return FALSE;
	g_libraries.erase(std::remove(g_libraries.begin(), g_libraries.end(), lib), g_libraries.end());
	delete lib;
	return TRUE;
}


DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buffer, DWORD size)
{
	const char *value = name != nullptr ? std::getenv(name) : nullptr;
	if (value == nullptr) return 0;
	std::snprintf(buffer, size, "%s", value);
	return (DWORD)std::strlen(buffer);
}

BOOL SetEnvironmentVariableA(LPCSTR name, LPCSTR value)
{
	if (name == nullptr) return FALSE;
	return value == nullptr ? ::unsetenv(name) == 0 : ::setenv(name, value, 1) == 0;
}

DWORD ExpandEnvironmentStringsA(LPCSTR src, LPSTR dst, DWORD size)
{
	if (src == nullptr) return 0;
	std::snprintf(dst, size, "%s", src);
	return (DWORD)std::strlen(dst) + 1;
}

void OutputDebugStringA(LPCSTR text)
{
	if (text == nullptr) return;
	std::fputs(text, stderr);
	std::fputc('\n', stderr);
}

void OutputDebugStringW(LPCWSTR text)
{
	if (text == nullptr) return;
	std::fprintf(stderr, "%ls\n", text);
}

BOOL IsDebuggerPresent(void) { return FALSE; }
void DebugBreak(void) { std::fflush(stderr); }

int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT)
{
	std::fprintf(stderr, "[MessageBox] %s: %s\n", caption != nullptr ? caption : "", text != nullptr ? text : "");
	return IDOK;
}

int MessageBoxW(HWND, LPCWSTR text, LPCWSTR caption, UINT)
{
	std::fprintf(stderr, "[MessageBox] %ls: %ls\n", caption != nullptr ? caption : L"", text != nullptr ? text : L"");
	return IDOK;
}

int GetSystemMetrics(int index)
{
	switch (index) {
		case SM_CXSCREEN: return 1920;
		case SM_CYSCREEN: return 1080;
		case SM_CXDRAG: return 4;
		case SM_CYDRAG: return 4;
		case SM_CMONITORS: return 1;
		default: return 0;
	}
}

BOOL GetVersionExA(OSVERSIONINFOA *info)
{
	if (info == nullptr) return FALSE;
	info->dwMajorVersion = 10;
	info->dwMinorVersion = 0;
	info->dwBuildNumber = 19045;
	info->dwPlatformId = 2;
	std::snprintf(info->szCSDVersion, sizeof(info->szCSDVersion), "%s", "");
	return TRUE;
}

static DWORD Clamp32(uint64_t value) { return (DWORD)std::min<uint64_t>(value, 0xffffffffull); }

static bool System_Memory(uint64_t *total, uint64_t *available, uint64_t *swap_total, uint64_t *swap_free)
{
	struct sysinfo info {};
	if (::sysinfo(&info) != 0) return false;
	const uint64_t unit = info.mem_unit != 0 ? (uint64_t)info.mem_unit : 1;
	*total = (uint64_t)info.totalram * unit;
	*available = (uint64_t)info.freeram * unit;
	*swap_total = (uint64_t)info.totalswap * unit;
	*swap_free = (uint64_t)info.freeswap * unit;
	return true;
}

void GlobalMemoryStatus(MEMORYSTATUS *status)
{
	if (status == nullptr) return;
	std::memset(status, 0, sizeof(*status));
	status->dwLength = sizeof(*status);
	uint64_t total = 0, available = 0, swap_total = 0, swap_free = 0;
	if (!System_Memory(&total, &available, &swap_total, &swap_free)) return;
	const DWORD used = total != 0 ? Clamp32(100 - (available * 100) / total) : 0;
	status->dwMemoryLoad = used > 100 ? 100 : used;
	status->dwTotalPhys = Clamp32(total);
	status->dwAvailPhys = Clamp32(available);
	status->dwTotalPageFile = Clamp32(total + swap_total);
	status->dwAvailPageFile = Clamp32(available + swap_free);
	status->dwTotalVirtual = status->dwTotalPageFile;
	status->dwAvailVirtual = status->dwAvailPageFile;
}

BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *status)
{
	if (status == nullptr) return FALSE;
	uint64_t total = 0, available = 0, swap_total = 0, swap_free = 0;
	if (!System_Memory(&total, &available, &swap_total, &swap_free)) return FALSE;
	std::memset(status, 0, sizeof(*status));
	status->dwLength = sizeof(*status);
	status->dwMemoryLoad = total != 0 ? (DWORD)std::min<uint64_t>(100, 100 - (available * 100) / total) : 0;
	status->ullTotalPhys = total;
	status->ullAvailPhys = available;
	status->ullTotalPageFile = total + swap_total;
	status->ullAvailPageFile = available + swap_free;
	status->ullTotalVirtual = total + swap_total;
	status->ullAvailVirtual = available + swap_free;
	status->ullAvailExtendedVirtual = 0;
	return TRUE;
}

BOOL SetProcessInformation(HANDLE, PROCESS_INFORMATION_CLASS, LPVOID, DWORD) { return TRUE; }
LANGID GetUserDefaultUILanguage(void) { return 0x0409; }

/* ------------------------------------------------------------------ strings */
int MultiByteToWideChar(UINT, DWORD, LPCSTR src, int src_len, LPWSTR dst, int dst_len)
{
	if (src == nullptr) return 0;
	if (src_len < 0) src_len = (int)std::strlen(src) + 1;
	if (dst == nullptr || dst_len == 0) return src_len;
	const int count = src_len < dst_len ? src_len : dst_len;
	for (int i = 0; i < count; ++i) dst[i] = (wchar_t)(unsigned char)src[i];
	return count;
}

int WideCharToMultiByte(UINT, DWORD, LPCWSTR src, int src_len, LPSTR dst, int dst_len, LPCSTR, BOOL *)
{
	if (src == nullptr) return 0;
	if (src_len < 0) src_len = (int)std::wcslen(src) + 1;
	if (dst == nullptr || dst_len == 0) return src_len;
	const int count = src_len < dst_len ? src_len : dst_len;
	for (int i = 0; i < count; ++i) dst[i] = (char)(src[i] & 0xff);
	return count;
}

LPSTR CharUpperA(LPSTR str)
{
	if (str == nullptr) return nullptr;
	for (char *p = str; *p != '\0'; ++p) *p = (char)std::toupper((unsigned char)*p);
	return str;
}

LPSTR CharLowerA(LPSTR str)
{
	if (str == nullptr) return nullptr;
	for (char *p = str; *p != '\0'; ++p) *p = (char)std::tolower((unsigned char)*p);
	return str;
}

int lstrlenA(LPCSTR str) { return str != nullptr ? (int)std::strlen(str) : 0; }
int lstrlenW(LPCWSTR str) { return str != nullptr ? (int)std::wcslen(str) : 0; }

LPSTR lstrcpyA(LPSTR dst, LPCSTR src)
{
	std::strcpy(dst, src != nullptr ? src : "");
	return dst;
}

int wsprintfA(LPSTR dst, LPCSTR fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	const int written = std::vsnprintf(dst, 1024, fmt, args);
	va_end(args);
	return written;
}

DWORD GetCurrentDirectoryW(DWORD size, LPWSTR buffer)
{
	char narrow[1024];
	const DWORD len = GetCurrentDirectoryA(sizeof(narrow), narrow);
	std::mbstowcs(buffer, narrow, size);
	return len;
}

BOOL SetConsoleCtrlHandler(void *, BOOL) { return TRUE; }

/* ------------------------------------------------------------------- memory */
void *VirtualAlloc(void *address, SIZE_T size, DWORD, DWORD)
{
	void *result = ::mmap(address, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	return result == MAP_FAILED ? nullptr : result;
}

BOOL VirtualFree(void *address, SIZE_T size, DWORD)
{
	return ::munmap(address, size) == 0;
}

BOOL VirtualProtect(void *address, SIZE_T size, DWORD, DWORD *old)
{
	if (old != nullptr) *old = PAGE_READWRITE;
	return ::mprotect(address, size, PROT_READ | PROT_WRITE) == 0;
}

HANDLE GetProcessHeap(void) { return (HANDLE)(intptr_t)-3; }
LPVOID HeapAlloc(HANDLE, DWORD, SIZE_T bytes) { return std::malloc(bytes); }
BOOL HeapFree(HANDLE, DWORD, LPVOID mem) { std::free(mem); return TRUE; }

HGLOBAL GlobalAlloc(UINT, SIZE_T bytes)
{
	void *block = std::malloc(bytes + sizeof(SIZE_T));
	if (block == nullptr) return nullptr;
	*static_cast<SIZE_T *>(block) = bytes;
	return (HGLOBAL)(static_cast<char *>(block) + sizeof(SIZE_T));
}

HGLOBAL GlobalFree(HGLOBAL mem)
{
	if (mem == nullptr) return nullptr;
	std::free(static_cast<char *>(mem) - sizeof(SIZE_T));
	return nullptr;
}

DWORD GlobalSize(HGLOBAL mem) { return mem != nullptr ? (DWORD)*reinterpret_cast<SIZE_T *>(static_cast<char *>(mem) - sizeof(SIZE_T)) : 0; }
LPVOID GlobalLock(HGLOBAL mem) { return mem; }
BOOL GlobalUnlock(HGLOBAL) { return TRUE; }

/* ------------------------------------------------------- user32 / gdi stubs */
static HANDLE Dummy_Handle()
{
	auto *h = new Compat_Handle();
	h->kind = CK_DUMMY;
	h->fd = -1;
	return h;
}

HDC GetDC(HWND) { return (HDC)Dummy_Handle(); }
int ReleaseDC(HWND, HDC dc) { if (dc != nullptr) CloseHandle(dc); return 1; }
HDC CreateCompatibleDC(HDC) { return (HDC)Dummy_Handle(); }
BOOL DeleteDC(HDC dc) { return dc != nullptr ? CloseHandle(dc) : FALSE; }
HGDIOBJ SelectObject(HDC, HGDIOBJ obj) { return obj; }
BOOL DeleteObject(HGDIOBJ obj) { if (obj != nullptr) CloseHandle(obj); return TRUE; }
BOOL GdiFlush(void) { return TRUE; }
HBITMAP CreateDIBSection(HDC, const BITMAPINFO *info, UINT, void **bits, HANDLE, DWORD)
{
	if (bits == nullptr) return (HBITMAP)Dummy_Handle();

	/*
	 * The engine asks for its own 16-bit 565 surface with a negative height (top row
	 * first). Size the allocation the way Windows does: rows rounded up to four bytes.
	 */
	if (info == nullptr || info->bmiHeader.biSize != sizeof(BITMAPINFOHEADER)) {
		*bits = nullptr;
		return nullptr;
	}

	LONG const width = info->bmiHeader.biWidth;
	LONG const height_signed = info->bmiHeader.biHeight;
	int const bpp = info->bmiHeader.biBitCount;
	LONG const height = height_signed > 0 ? height_signed : -height_signed;
	if (width <= 0 || height <= 0 || bpp <= 0 || bpp > 64) {
		*bits = nullptr;
		return nullptr;
	}

	size_t const row_bytes = (((size_t)width * bpp + 31) / 32) * 4;
	size_t const bytes = row_bytes * (size_t)height;
	*bits = std::calloc(bytes, 1);
	if (*bits == nullptr) return nullptr;

	auto *h = new Compat_Handle();
	h->kind = CK_DUMMY;
	h->fd = -1;
	h->dib_width = width;
	h->dib_height = height_signed;
	h->dib_bpp = bpp;
	h->dib_row_bytes = row_bytes;
	h->dib_header = info->bmiHeader;
	h->dib_bits = *bits;
	return (HBITMAP)h;
}
HBITMAP CreateCompatibleBitmap(HDC, int, int) { return (HBITMAP)Dummy_Handle(); }
HFONT CreateFontA(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR) { return (HFONT)Dummy_Handle(); }
HGDIOBJ GetStockObject(int) { return (HGDIOBJ)(intptr_t)-4; }
COLORREF SetTextColor(HDC, COLORREF color) { return color; }
COLORREF SetBkColor(HDC, COLORREF color) { return color; }
int SetBkMode(HDC, int mode) { return mode; }
BOOL TextOutA(HDC, int, int, LPCSTR, int)
{
	COMPAT_WARN_ONCE("TextOutA has no GDI surface on POSIX; the SDL/bgfx renderer draws the text");
	return TRUE;
}
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD)
{
	COMPAT_WARN_ONCE("BitBlt has no GDI surface on POSIX; surface pixels are read and written directly");
	return TRUE;
}
int StretchDIBits(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD)
{
	COMPAT_WARN_ONCE("StretchDIBits has no GDI surface on POSIX; the SDL/bgfx renderer owns the pixels");
	return 1;
}
BOOL SetDIBitsToDevice(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void *, const BITMAPINFO *, UINT)
{
	COMPAT_WARN_ONCE("SetDIBitsToDevice has no GDI surface on POSIX; the SDL/bgfx renderer owns the pixels");
	return TRUE;
}
HCURSOR SetCursor(HCURSOR cursor) { return cursor; }
HCURSOR LoadCursorA(HINSTANCE, LPCSTR) { return (HCURSOR)(intptr_t)-5; }
BOOL ShowWindow(HWND, int) { return TRUE; }
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
HWND SetCapture(HWND wnd) { HWND previous = g_capture_window; g_capture_window = wnd; return previous; }
BOOL ReleaseCapture(void) { g_capture_window = nullptr; return TRUE; }
BOOL GetClientRect(HWND, RECT *rect) { if (rect != nullptr) { rect->left = 0; rect->top = 0; rect->right = 640; rect->bottom = 480; } return TRUE; }
BOOL GetWindowRect(HWND, RECT *rect) { return GetClientRect(nullptr, rect); }
BOOL InvalidateRect(HWND, const RECT *, BOOL) { return TRUE; }
BOOL UpdateWindow(HWND) { return TRUE; }
ATOM RegisterClassA(const WNDCLASSA *) { return 1; }
HWND CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID) { return (HWND)Dummy_Handle(); }
LRESULT DefWindowProcA(HWND, UINT, WPARAM, LPARAM) { return 0; }
LRESULT CallWindowProcA(WNDPROC proc, HWND wnd, UINT msg, WPARAM wp, LPARAM lp) { return proc != nullptr ? proc(wnd, msg, wp, lp) : 0; }
BOOL PeekMessageA(MSG *, HWND, UINT, UINT, UINT) { return FALSE; }
BOOL GetMessageA(MSG *, HWND, UINT, UINT) { return FALSE; }
BOOL TranslateMessage(const MSG *) { return FALSE; }
LRESULT DispatchMessageA(const MSG *) { return 0; }
BOOL PostMessageA(HWND, UINT, WPARAM, LPARAM) { return TRUE; }
void PostQuitMessage(int code) { std::exit(code); }
void PostQuitMessageA(int code) { std::exit(code); }
LRESULT SendMessageA(HWND, UINT, WPARAM, LPARAM) { return 0; }
UINT_PTR SetTimer(HWND, UINT_PTR id, UINT, void *) { return id; }
BOOL KillTimer(HWND, UINT_PTR) { return TRUE; }
int GetKeyState(int) { return 0; }
short GetAsyncKeyState(int) { return 0; }
BOOL SetForegroundWindow(HWND) { return TRUE; }
HWND GetForegroundWindow(void) { return nullptr; }
BOOL DestroyWindow(HWND) { return TRUE; }
BOOL IsWindow(HWND) { return TRUE; }
BOOL IsWindowVisible(HWND) { return TRUE; }
int GetWindowLongA(HWND, int) { return 0; }
int SetWindowLongA(HWND, int, int value) { return value; }
HICON LoadIconA(HINSTANCE, LPCSTR) { return (HICON)(intptr_t)-6; }
BOOL AdjustWindowRect(RECT *rect, DWORD, BOOL) { return rect != nullptr; }
BOOL ClientToScreen(HWND, POINT *) { return TRUE; }
BOOL ScreenToClient(HWND, POINT *) { return TRUE; }
BOOL SetWindowTextA(HWND, LPCSTR) { return TRUE; }
int GetWindowTextA(HWND, LPSTR buffer, int size) { if (size > 0 && buffer != nullptr) buffer[0] = '\0'; return 0; }
BOOL ClipCursor(const RECT *) { return TRUE; }
BOOL GetCursorPos(POINT *pt) { if (pt != nullptr) { pt->x = 0; pt->y = 0; } return TRUE; }
BOOL SetCursorPos(int, int) { return TRUE; }
int ShowCursor(BOOL) { return 0; }
HKL GetKeyboardLayout(DWORD) { return (HKL)(intptr_t)-7; }
int ToUnicodeEx(UINT, UINT, const BYTE *, LPWSTR buffer, int size, UINT, HKL)
{
	if (size > 0 && buffer != nullptr) buffer[0] = 0;
	return 0;
}
int MapVirtualKeyA(UINT code, UINT) { return (int)code; }
UINT MapVirtualKeyExA(UINT code, UINT, HKL) { return code; }
int GetKeyboardLayoutList(int count, HKL *list)
{
	if (list != nullptr && count > 0) list[0] = (HKL)(intptr_t)-7;
	return 1;
}

/* ----------------------------------------------------------------- registry */
struct Compat_Key { char path[512]; };

static void Registry_Path(char *buffer, size_t size, HKEY root, LPCSTR sub)
{
	const char *prefix = "HKLM";
	if (root == HKEY_CURRENT_USER) prefix = "HKCU";
	else if (root == HKEY_CLASSES_ROOT) prefix = "HKCR";
	if (sub == nullptr) sub = "";
	std::snprintf(buffer, size, "/tmp/opents-registry-%s.ini", prefix);
}

static FILE *Registry_Open(HKEY root, LPCSTR sub, const char *mode, char *file, size_t file_size)
{
	Registry_Path(file, file_size, root, sub);
	return std::fopen(file, mode);
}

static HKEY Make_Key(HKEY root, LPCSTR sub)
{
	auto *key = new Compat_Key();
	const char *prefix = "HKLM";
	if (root == HKEY_CURRENT_USER) prefix = "HKCU";
	else if (root == HKEY_CLASSES_ROOT) prefix = "HKCR";
	std::snprintf(key->path, sizeof(key->path), "%s\\%s", prefix, sub != nullptr ? sub : "");
	return (HKEY)key;
}

LONG RegOpenKeyExA(HKEY root, LPCSTR sub, DWORD, DWORD, HKEY *result)
{
	if (result == nullptr) return 2;
	*result = Make_Key(root, sub);
	return 0;
}

LONG RegCreateKeyExA(HKEY root, LPCSTR sub, DWORD, LPSTR, DWORD, DWORD, SECURITY_ATTRIBUTES *, HKEY *result, DWORD *disposition)
{
	if (result == nullptr) return 2;
	*result = Make_Key(root, sub);
	if (disposition != nullptr) *disposition = 1;
	char file[512];
	FILE *handle = Registry_Open(root, sub, "a+", file, sizeof(file));
	if (handle != nullptr) std::fclose(handle);
	return 0;
}

LONG RegCloseKey(HKEY key)
{
	delete static_cast<Compat_Key *>(key);
	return 0;
}

static void Split_Key(HKEY key, const char **prefix, const char **sub)
{
	auto *k = static_cast<Compat_Key *>(key);
	static char scratch[512];
	std::snprintf(scratch, sizeof(scratch), "%s", k != nullptr ? k->path : "");
	char *backslash = std::strchr(scratch, '\\');
	if (backslash != nullptr) { *backslash = '\0'; *sub = backslash + 1; }
	else *sub = "";
	*prefix = scratch;
}

LONG RegQueryValueExA(HKEY key, LPCSTR name, DWORD *, DWORD *type, BYTE *data, DWORD *size)
{
	if (data == nullptr || size == nullptr) return 2;
	std::snprintf(reinterpret_cast<char *>(data), *size, "%s", "");
	if (type != nullptr) *type = REG_SZ;
	return 2; /* ERROR_FILE_NOT_FOUND: the engine falls back to its defaults */
}

LONG RegSetValueExA(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD) { return 0; }
LONG RegDeleteValueA(HKEY, LPCSTR) { return 0; }
LONG RegEnumKeyExA(HKEY, DWORD index, LPSTR, DWORD *, DWORD *, LPSTR, DWORD *, FILETIME *) { return index == 0 ? 259 : 0; }
LONG RegDeleteKeyA(HKEY, LPCSTR) { return 0; }

/* ---------------------------------------------------------------- CRT extras */
int _controlfp(int, int) { return _CW_DEFAULT; }
int _controlfp_s(unsigned int *current, unsigned int, unsigned int)
{
	if (current != nullptr) *current = _CW_DEFAULT;
	return 0;
}
int _control87(unsigned int, unsigned int) { return _CW_DEFAULT; }

errno_t freopen_s(FILE **stream, const char *path, const char *mode, FILE *old)
{
	FILE *result = std::freopen(path, mode, old);
	if (stream != nullptr) *stream = result;
	return result != nullptr ? 0 : 1;
}

errno_t fopen_s(FILE **stream, const char *path, const char *mode)
{
	FILE *result = std::fopen(path, mode);
	if (stream != nullptr) *stream = result;
	return result != nullptr ? 0 : 1;
}

int filelength(int fd)
{
	struct stat st {};
	if (::fstat(fd, &st) != 0) return -1;
	return (int)st.st_size;
}

char *_fullpath(char *buffer, const char *path, size_t size) { return GetFullPathNameA(path, (DWORD)size, buffer, nullptr) > 0 ? buffer : nullptr; }
int _open(const char *path, int flags, ...) { return ::open(path, flags, 0666); }
int _close(int fd) { return ::close(fd); }
int _read(int fd, void *buffer, unsigned int count) { return (int)::read(fd, buffer, count); }
int _write(int fd, const void *buffer, unsigned int count) { return (int)::write(fd, buffer, count); }
long _lseek(int fd, long offset, int origin) { return (long)::lseek(fd, offset, origin); }
int _unlink(const char *path) { return ::unlink(path); }

/* --------------------------------------------------------------- entry point */
extern int CALLBACK WinMain(HINSTANCE instance, HINSTANCE previous, char *command_line, int show);

extern "C" void Opents_Compat_Set_Argv(int argc, char **argv);

int main(int argc, char **argv)
{
	Opents_Compat_Set_Argv(argc, argv);
	return WinMain(nullptr, nullptr, GetCommandLineA(), SW_SHOW);
}

/* ------------------------------------------------------------------ additions */
int SaveDC(HDC) { return 1; }
BOOL RestoreDC(HDC, int) { return TRUE; }
int GetObjectA(HGDIOBJ obj, int size, void *data)
{
	if (data == nullptr || size <= 0) return 0;

	/*
	 * A DIB section query wants the record back with the row pitch it will actually
	 * see, so the surface picks up the four-byte-rounded stride rather than guessing.
	 */
	if (size == (int)sizeof(DIBSECTION) && obj != nullptr) {
		auto *h = static_cast<Compat_Handle *>(obj);
		if (h->kind == CK_DUMMY && h->dib_width > 0) {
			auto *section = static_cast<DIBSECTION *>(data);
			std::memset(section, 0, sizeof(*section));
			section->dsBm.bmType = 0;
			section->dsBm.bmWidth = h->dib_width;
			section->dsBm.bmHeight = h->dib_height;
			section->dsBm.bmWidthBytes = h->dib_row_bytes;
			section->dsBm.bmPlanes = 1;
			section->dsBm.bmBitsPixel = h->dib_bpp;
			section->dsBmih = h->dib_header;
			section->dsBm.bmBits = h->dib_bits;
			return (int)sizeof(DIBSECTION);
		}
	}

	auto *h = As_Handle(obj, CK_DUMMY);
	if (size >= (int)sizeof(LOGFONT)) {
		auto *font = static_cast<LOGFONT *>(data);
		std::memset(font, 0, sizeof(*font));
		font->lfHeight = h != nullptr ? h->font_height : 16;
		font->lfWidth = 0;
		font->lfCharSet = ANSI_CHARSET;
		if (h != nullptr) std::snprintf(font->lfFaceName, sizeof(font->lfFaceName), "%s", h->name);
		return (int)sizeof(LOGFONT);
	}
	std::memset(data, 0, (size_t)size);
	return size;
}
BOOL AttachConsole(DWORD) { return FALSE; }
BOOL FreeConsole(void) { return TRUE; }
unsigned long inet_addr(const char *address)
{
	if (address == nullptr) return 0;
	unsigned int a = 0, b = 0, c = 0, d = 0;
	if (std::sscanf(address, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return 0xFFFFFFFFu;
	return (a << 24) | (b << 16) | (c << 8) | d;
}
char *inet_ntoa(unsigned long address)
{
	static char buffer[32];
	std::snprintf(buffer, sizeof(buffer), "%lu.%lu.%lu.%lu", (address >> 24) & 0xff, (address >> 16) & 0xff,
	              (address >> 8) & 0xff, address & 0xff);
	return buffer;
}
int WSAGetLastError(void) { return 0; }
int GetWindowTextLengthA(HWND) { return 0; }
HWND FindWindowA(LPCSTR, LPCSTR) { return nullptr; }
HWND FindWindowExA(HWND, HWND, LPCSTR, LPCSTR) { return nullptr; }
int LoadStringA(HINSTANCE instance, UINT id, LPSTR buffer, int size)
{
	if (buffer == nullptr || size <= 0) return 0;
	buffer[0] = '\0';

	Compat_Library const *lib = As_Library(instance);
	if (lib == nullptr || id == 0) return 0;

	uint32_t strings = 0;
	uint32_t block = 0;
	uint32_t language = 0;
	uint32_t entry = 0;
	uint8_t data_entry[16];
	if (!Resource_Find_Id(*lib, lib->resource_rva, 6, strings) ||
	    !Resource_Find_Id(*lib, strings, (id >> 4) + 1, block) ||
	    !Resource_First_Id(*lib, block, language) ||
	    !Read_Rva(*lib, language, data_entry, sizeof(data_entry))) {
		return 0;
	}

	uint32_t const data_rva = Le_U32(data_entry);
	uint32_t const data_size = Le_U32(data_entry + 4);
	size_t const offset = Rva_Offset(*lib, data_rva, data_size);
	if (offset == NO_OFFSET) return 0;

	size_t cursor = offset;
	size_t const end = offset + data_size;
	std::string text;
	for (uint32_t index = 0; index <= (id & 0xf); ++index) {
		if (cursor + 2 > end) return 0;
		uint32_t const length = Le_U16(lib->bytes.data() + cursor);
		cursor += 2;
		if (length > (end - cursor) / 2) return 0;
		if (index == (id & 0xf)) {
			text = Utf16_Utf8(lib->bytes.data() + cursor, length);
			size_t const nul = text.find('\0');
			if (nul != std::string::npos) text.resize(nul);
			break;
		}
		cursor += (size_t)length * 2;
	}

	size_t copied = std::min(text.size(), (size_t)size - 1);
	while (copied > 0 && ((uint8_t)text[copied] & 0xc0) == 0x80) --copied;
	std::memcpy(buffer, text.data(), copied);
	buffer[copied] = '\0';
	return (int)copied;
}

/* ------------------------------------------------------- CRT aligned memory */
struct Aligned_Block { void *base; size_t size; size_t alignment; };

static size_t Aligned_To_Power_Of_Two(size_t value)
{
	size_t alignment = sizeof(void *);
	while (alignment < value) alignment <<= 1;
	return alignment;
}

void *_aligned_malloc(size_t size, size_t alignment)
{
	const size_t align = Aligned_To_Power_Of_Two(alignment);
	void *base = std::malloc(size + align + sizeof(Aligned_Block));
	if (base == nullptr) return nullptr;
	uintptr_t const raw = (uintptr_t)base + sizeof(Aligned_Block);
	void *aligned = (void *)((raw + align - 1) & ~(uintptr_t)(align - 1));
	auto *block = reinterpret_cast<Aligned_Block *>(aligned) - 1;
	block->base = base;
	block->size = size;
	block->alignment = align;
	return aligned;
}

void _aligned_free(void *ptr)
{
	if (ptr == nullptr) return;
	auto *block = reinterpret_cast<Aligned_Block *>(ptr) - 1;
	std::free(block->base);
}

void *_aligned_realloc(void *ptr, size_t size, size_t alignment)
{
	void *result = _aligned_malloc(size, alignment);
	if (result == nullptr) return nullptr;
	if (ptr != nullptr) {
		auto *old = reinterpret_cast<Aligned_Block *>(ptr) - 1;
		std::memcpy(result, ptr, std::min(size, old->size));
		_aligned_free(ptr);
	}
	return result;
}

/* -------------------------------------------------- GDI text metrics fallback */
static LONG Font_Height(HDC dc)
{
	auto *h = As_Handle(dc, CK_DUMMY);
	return h != nullptr && h->font_height > 0 ? h->font_height : 16;
}

HFONT CreateFontIndirectA(const LOGFONT *font)
{
	auto *h = static_cast<Compat_Handle *>(Dummy_Handle());
	LONG height = font != nullptr ? font->lfHeight : 16;
	h->font_height = height < 0 ? -height : height;
	if (font != nullptr) std::snprintf(h->name, sizeof(h->name), "%s", font->lfFaceName);
	return (HFONT)h;
}

BOOL GetTextMetricsA(HDC dc, TEXTMETRIC *metrics)
{
	if (metrics == nullptr) return FALSE;
	std::memset(metrics, 0, sizeof(*metrics));
	const LONG height = Font_Height(dc);
	metrics->tmHeight = height;
	metrics->tmAscent = (height * 4 + 4) / 5;
	metrics->tmDescent = height - metrics->tmAscent;
	metrics->tmAveCharWidth = std::max(1L, height / 2);
	metrics->tmMaxCharWidth = height;
	metrics->tmFirstChar = 32;
	metrics->tmLastChar = 255;
	metrics->tmDefaultChar = 32;
	metrics->tmBreakChar = 32;
	metrics->tmPitchAndFamily = DEFAULT_PITCH;
	return TRUE;
}

BOOL GetTextExtentPoint32A(HDC dc, LPCSTR text, int len, SIZE *size)
{
	if (size == nullptr) return FALSE;
	const LONG height = Font_Height(dc);
	const int count = len >= 0 ? len : (text != nullptr ? (int)std::strlen(text) : 0);
	size->cx = std::max(1L, height / 2) * count;
	size->cy = height;
	return TRUE;
}

UINT SetTextAlign(HDC, UINT align) { return align; }
BOOL ModifyWorldTransform(HDC, const void *, DWORD) { return TRUE; }
BOOL DPtoLP(HDC, POINT *points, int count)
{
	return points != nullptr && count >= 0;
}
BOOL SetViewportOrgEx(HDC, int, int, POINT *old) { if (old != nullptr) { old->x = 0; old->y = 0; } return TRUE; }
BOOL SetWindowOrgEx(HDC, int, int, POINT *old) { if (old != nullptr) { old->x = 0; old->y = 0; } return TRUE; }

BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD)
{
	COMPAT_WARN_ONCE("StretchBlt has no GDI surface on POSIX; the SDL/bgfx renderer owns the pixels");
	return TRUE;
}

/* ----------------------------------------- window subclassing, focus, capture */
static HWND g_focus_window = nullptr;

BOOL SetWindowSubclass(HWND, SUBCLASSPROC, UINT_PTR, DWORD_PTR)
{
	COMPAT_WARN_ONCE("SetWindowSubclass is a Win32 message hook; SDL delivers window events directly");
	return TRUE;
}
BOOL RemoveWindowSubclass(HWND, SUBCLASSPROC, UINT_PTR) { return TRUE; }
LRESULT DefSubclassProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) { return DefWindowProcA(wnd, msg, wp, lp); }
HWND SetFocus(HWND wnd) { HWND previous = g_focus_window; g_focus_window = wnd; return previous; }
HWND GetCapture(void) { return g_capture_window; }

bool SDL_RegisterApp(const char *, uint32_t, void *) { return true; }
void SDL_UnregisterApp(void) {}

/* ------------------------------------------------------------ keyboard text */
LPWSTR CharUpperW(LPWSTR str)
{
	if (str == nullptr) return nullptr;
	for (LPWSTR p = str; *p != L'\0'; ++p) *p = (WCHAR)std::towupper((wint_t)*p);
	return str;
}

UINT MapVirtualKeyExW(UINT code, UINT type, HKL)
{
	if (type == MAPVK_VSC_TO_VK_EX || type == MAPVK_VSC_TO_VK) return code;
	if (type == MAPVK_VK_TO_CHAR) {
		if (code >= '0' && code <= '9') return code;
		if (code >= 'A' && code <= 'Z') return code;
		if (code >= VK_NUMPAD0 && code <= VK_NUMPAD9) return '0' + (code - VK_NUMPAD0);
		return 0;
	}
	return 0;
}

/* ---------------------------------------------------- Windows version records */
DWORD GetFileVersionInfoSizeA(LPCSTR, DWORD *)
{
	COMPAT_WARN_ONCE("PE version resources are unavailable in a native ELF build; no version record is synthesized");
	return 0;
}
BOOL GetFileVersionInfoA(LPCSTR, DWORD, DWORD, LPVOID) { return FALSE; }
BOOL VerQueryValueA(LPCVOID, LPCSTR, LPVOID *, UINT *) { return FALSE; }

/* ------------------------------------------------------------- WinMain logger */
void Debug_Init(void)
{
	int wide_count = 0;
	LPWSTR *wide_argv = CommandLineToArgvW(GetCommandLineW(), &wide_count);
	std::vector<std::string> storage;
	std::vector<char const *> arguments;
	for (int i = 0; i < wide_count; ++i) {
		const int length = WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, nullptr, 0, nullptr, nullptr);
		if (length <= 0) continue;
		std::string text((size_t)length, '\0');
		WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, text.data(), length, nullptr, nullptr);
		storage.push_back(std::move(text));
	}
	for (std::string &text : storage) arguments.push_back(text.c_str());
	Debug_Init((int)arguments.size(), arguments.data());
	LocalFree(wide_argv);
}

/* ------------------------------------------------------------------ more additions */
UINT GetACP(void) { return 1252; }
BOOL InitCommonControls(void) { return TRUE; }
int InitCommonControlsEx(const void *) { return 1; }
BOOL CompareFileTime(const FILETIME *a, const FILETIME *b)
{
	if (a == nullptr || b == nullptr) return 0;
	const uint64_t x = ((uint64_t)a->dwHighDateTime << 32) | a->dwLowDateTime;
	const uint64_t y = ((uint64_t)b->dwHighDateTime << 32) | b->dwLowDateTime;
	return x < y ? (LONG)-1 : (x > y ? 1 : 0);
}
DWORD GetDoubleClickTime(void) { return 500; }

int SetStretchBltMode(HDC, int mode) { return mode; }
int SetGraphicsMode(HDC, int mode) { return mode; }
int GetGraphicsMode(HDC) { return 1; }
BOOL FileTimeToLocalFileTime(const FILETIME *in, FILETIME *out)
{
	if (in == nullptr || out == nullptr) return FALSE;
	SYSTEMTIME utc {};
	if (!FileTimeToSystemTime(in, &utc)) return FALSE;
	time_t seconds = ::time(nullptr);
	struct tm local {};
	::localtime_r(&seconds, &local);
	const time_t utc_seconds = ::timegm(&local);
	const int64_t offset = (int64_t)(utc_seconds - seconds);
	const uint64_t ticks = (((uint64_t)in->dwHighDateTime << 32) | in->dwLowDateTime) + (int64_t)offset * 10000000ll;
	out->dwLowDateTime = (DWORD)(ticks & 0xffffffffu);
	out->dwHighDateTime = (DWORD)(ticks >> 32);
	return TRUE;
}
BOOL LocalFileTimeToFileTime(const FILETIME *in, FILETIME *out)
{
	if (in == nullptr || out == nullptr) return FALSE;
	SYSTEMTIME wall {};
	if (!FileTimeToSystemTime(in, &wall)) return FALSE;
	time_t seconds = ::time(nullptr);
	struct tm local {};
	::localtime_r(&seconds, &local);
	const int64_t offset = (int64_t)(::timegm(&local) - seconds);
	const uint64_t ticks = (((uint64_t)in->dwHighDateTime << 32) | in->dwLowDateTime) - (int64_t)offset * 10000000ll;
	out->dwLowDateTime = (DWORD)(ticks & 0xffffffffu);
	out->dwHighDateTime = (DWORD)(ticks >> 32);
	return TRUE;
}

static void System_Time_Tm(const SYSTEMTIME *st, struct tm *out)
{
	const time_t now = ::time(nullptr);
	::localtime_r(&now, out);
	if (st == nullptr) return;
	out->tm_year = st->wYear - 1900;
	out->tm_mon = st->wMonth != 0 ? st->wMonth - 1 : 0;
	out->tm_mday = st->wDay != 0 ? st->wDay : 1;
	out->tm_hour = st->wHour;
	out->tm_min = st->wMinute;
	out->tm_sec = st->wSecond;
}

static int Format_System_Time(const SYSTEMTIME *st, LPCSTR format, LPSTR output, int size, bool time_mode)
{
	if (output == nullptr || size <= 0) return 0;
	struct tm value {};
	System_Time_Tm(st, &value);
	if (format == nullptr || format[0] == '\0') format = time_mode ? "%H:%M" : "%x";
	const size_t written = std::strftime(output, (size_t)size, format, &value);
	return (int)written;
}

int GetDateFormatA(LANGID, DWORD, const SYSTEMTIME *date, LPCSTR format, LPSTR output, int size)
{
	return Format_System_Time(date, format, output, size, false);
}

int GetTimeFormatA(LANGID, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR output, int size)
{
	if (format == nullptr && (flags & TIME_NOSECONDS) == 0) {
		struct tm value {};
		System_Time_Tm(time, &value);
		const size_t written = std::strftime(output, (size_t)size, "%H:%M:%S", &value);
		return (int)written;
	}
	return Format_System_Time(time, format, output, size, true);
}
UINT GetWindowsDirectoryA(LPSTR buffer, UINT size) { std::snprintf(buffer, size, "/tmp"); return 4; }
UINT GetSystemDirectoryA(LPSTR buffer, UINT size) { std::snprintf(buffer, size, "/tmp"); return 4; }
/* A LocalFree-able block: the count precedes the pointer handed to callers. */
struct Compat_Argv_Block { int count; LPWSTR args[1]; };

LPWSTR *CommandLineToArgvW(LPCWSTR command_line, int *count)
{
	if (count != nullptr) *count = 0;
	if (command_line == nullptr) command_line = L"";

	std::vector<std::wstring> arguments;
	std::wstring current;
	bool quoted = false;
	bool started = false;
	int backslashes = 0;
	for (const wchar_t *p = command_line;; ++p) {
		const wchar_t ch = *p;
		if (ch == L'\\') { ++backslashes; started = true; continue; }
		if (ch == L'"') {
			current.append((size_t)(backslashes / 2), L'\\');
			if ((backslashes & 1) != 0) current.push_back(L'"');
			else quoted = !quoted;
			backslashes = 0;
			started = true;
			continue;
		}
		current.append((size_t)backslashes, L'\\');
		backslashes = 0;
		if (!quoted && (ch == L' ' || ch == L'\t' || ch == L'\0')) {
			if (started || !current.empty()) arguments.push_back(current);
			current.clear();
			started = false;
			if (ch == L'\0') break;
			continue;
		}
		if (ch == L'\0') break;
		current.push_back(ch);
		started = true;
	}
	if (arguments.empty()) {
		std::wstring exe(g_exe_path, g_exe_path + std::strlen(g_exe_path));
		arguments.push_back(exe);
	}

	const size_t bytes = sizeof(Compat_Argv_Block) + (arguments.size() - 1) * sizeof(LPWSTR);
	auto *block = static_cast<Compat_Argv_Block *>(std::malloc(bytes));
	if (block == nullptr) return nullptr;
	block->count = (int)arguments.size();
	for (size_t i = 0; i < arguments.size(); ++i) {
		auto *text = static_cast<LPWSTR>(std::malloc((arguments[i].size() + 1) * sizeof(WCHAR)));
		if (text == nullptr) { block->count = (int)i; LocalFree(block->args); return nullptr; }
		arguments[i].copy(text, arguments[i].size());
		text[arguments[i].size()] = L'\0';
		block->args[i] = text;
	}
	block->args[arguments.size()] = nullptr;
	if (count != nullptr) *count = block->count;
	return block->args;
}

HLOCAL LocalFree(HLOCAL mem)
{
	if (mem == nullptr) return nullptr;
	auto *strings = static_cast<LPWSTR *>(mem);
	auto *block = reinterpret_cast<Compat_Argv_Block *>(static_cast<char *>(mem) - offsetof(Compat_Argv_Block, args));
	for (int i = 0; i < block->count; ++i) std::free(strings[i]);
	std::free(block);
	return nullptr;
}
