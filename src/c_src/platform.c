/*
 * RingCFFI - Platform-specific library loader (Windows UTF-16)
 * Author: Youssef Saeed <youssefelkholey@gmail.com>
 * Copyright (c) 2026
 */

#include "ring_cffi_internal.h"

#ifdef _WIN32
FFI_LibHandle FFI_LoadLib_UTF8(const char *path)
{
	if (!path)
		return NULL;
	int wlen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
	if (wlen == 0)
		return NULL;
	wchar_t *wpath = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
	if (!wpath)
		return NULL;
	MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, wlen);
	HMODULE handle = LoadLibraryW(wpath);
	free(wpath);
	return handle;
}

const char *FFI_LibError_Win32(void)
{
	static FFI_TLS char err_buf[512];
	DWORD err = GetLastError();
	DWORD n = FormatMessageA(
		FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		err_buf, (DWORD)sizeof(err_buf), NULL);
	if (n == 0) {
		snprintf(err_buf, sizeof(err_buf), "LoadLibrary failed (error %lu)", (unsigned long)err);
	} else {
		while (n > 0 && (err_buf[n - 1] == '\r' || err_buf[n - 1] == '\n' || err_buf[n - 1] == ' '))
			err_buf[--n] = '\0';
	}
	return err_buf;
}
#endif
