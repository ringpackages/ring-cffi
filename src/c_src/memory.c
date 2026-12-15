/*
 * RingCFFI - Memory allocation, pointer casts, and C string / wide-string helpers
 * Author: Youssef Saeed <youssefelkholey@gmail.com>
 * Copyright (c) 2026
 */

#include "ring_cffi_internal.h"

void *ffi_alloc(FFI_Context *ctx, FFI_Type *type)
{
	if (!ctx || !type)
		return NULL;

	size_t size = type->size;
	if (size == 0)
		size = sizeof(void *);

	void *ptr = ring_state_calloc(ctx->ring_state, 1, size);
	if (!ptr) {
		ffi_set_error(ctx, "Out of memory allocating %zu bytes", size);
		return NULL;
	}

	return ptr;
}

void *ffi_alloc_array(FFI_Context *ctx, FFI_Type *type, size_t count)
{
	if (!ctx || !type || count == 0)
		return NULL;

	size_t elem_size = type->size;
	if (elem_size == 0)
		elem_size = sizeof(void *);

	size_t total = elem_size * count;
	if (count != 0 && total / count != elem_size) {
		ffi_set_error(ctx, "Integer overflow in array allocation");
		return NULL;
	}
	void *ptr = ring_state_calloc(ctx->ring_state, count, elem_size);
	if (!ptr) {
		ffi_set_error(ctx, "Out of memory allocating array of %zu elements", count);
		return NULL;
	}

	return ptr;
}

void *ffi_offset(void *ptr, ptrdiff_t offset)
{
	if (!ptr)
		return NULL;
	return (char *)ptr + offset;
}

char *ffi_string_new(FFI_Context *ctx, const char *str)
{
	if (!str)
		return NULL;
	char *result = ffi_cstring_unescape(ctx->ring_state, str);
	return result ? result : NULL;
}

RING_FUNC(ring_cffi_new)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_new(type [, count]) expects type name");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *type_name = RING_API_GETSTRING(1);
	size_t count = 1;

	if (RING_API_PARACOUNT >= 2 && RING_API_ISNUMBER(2)) {
		double raw_count = RING_API_GETNUMBER(2);
		if (raw_count < 0) {
			RING_API_ERROR("ffi_new: count must be non-negative");
			return;
		}
		count = (size_t)raw_count;
	}

	FFI_Type *type = ffi_type_parse(ctx, type_name);
	if (!type) {
		RING_API_ERROR("Unknown type");
		return;
	}

	void *ptr;
	if (count > 1) {
		ptr = ffi_alloc_array(ctx, type, count);
	} else {
		ptr = ffi_alloc(ctx, type);
	}

	if (!ptr) {
		RING_API_ERROR(ffi_get_error(ctx));
		return;
	}

	RING_API_RETMANAGEDCPOINTER(ptr, "FFI_Ptr", ffi_gc_free_ptr);
}

RING_FUNC(ring_cffi_nullptr) { RING_API_RETCPOINTER(NULL, "FFI_Ptr"); }

RING_FUNC(ring_cffi_isnull)
{
	if (RING_API_PARACOUNT != 1) {
		RING_API_ERROR("ffi_isnull(ptr) expects one argument");
		return;
	}

	if (RING_API_ISNUMBER(1) && RING_API_GETNUMBER(1) == 0) {
		RING_API_RETNUMBER(1);
		return;
	}

	if (!RING_API_ISCPOINTER(1)) {
		RING_API_RETNUMBER(1);
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	RING_API_RETNUMBER(ptr == NULL ? 1 : 0);
}

RING_FUNC(ring_cffi_string)
{
	if (RING_API_PARACOUNT != 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_string(str) expects a string");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *str = RING_API_GETSTRING(1);

	char *copy = ffi_string_new(ctx, str);
	if (!copy) {
		RING_API_ERROR("Out of memory");
		return;
	}

	RING_API_RETMANAGEDCPOINTER(copy, "FFI_String", ffi_gc_free_ptr);
}

RING_FUNC(ring_cffi_tostring)
{
	if (RING_API_PARACOUNT != 1) {
		RING_API_ERROR("ffi_tostring(ptr) expects a pointer");
		return;
	}
	if (RING_API_ISSTRING(1)) {
		RING_API_RETSTRING(RING_API_GETSTRING(1));
		return;
	}
	if (!RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_tostring(ptr) expects a pointer");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	char *ptr = (char *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_RETSTRING("");
		return;
	}

	RING_API_RETSTRING(ptr);
}

RING_FUNC(ring_cffi_errno) { RING_API_RETNUMBER(errno); }

RING_FUNC(ring_cffi_strerror)
{
	int err = errno;
	if (RING_API_PARACOUNT >= 1 && RING_API_ISNUMBER(1)) {
		err = (int)RING_API_GETNUMBER(1);
	}
	RING_API_RETSTRING(strerror(err));
}

RING_FUNC(ring_cffi_offset)
{
	if (RING_API_PARACOUNT < 2) {
		RING_API_ERROR("ffi_offset(ptr, bytes) expects 2 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISNUMBER(2)) {
		RING_API_ERROR("ffi_offset: ptr must be a pointer, bytes must be a number");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_RETCPOINTER(NULL, "FFI_Ptr");
		return;
	}

	ptrdiff_t offset = (ptrdiff_t)RING_API_GETNUMBER(2);
	void *new_ptr = ffi_offset(ptr, offset);
	RING_API_RETCPOINTER(new_ptr, "FFI_Ptr");
}

RING_FUNC(ring_cffi_cast)
{
	if (RING_API_PARACOUNT < 2) {
		RING_API_ERROR("ffi_cast(ptr, type) requires 2 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_cast: invalid parameters");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	const char *new_type = RING_API_GETSTRING(2);

	RING_API_RETCPOINTER(ptr, new_type);
}

RING_FUNC(ring_cffi_string_array)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISLIST(1)) {
		RING_API_ERROR("ffi_string_array(list) requires a list of strings");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *str_list = RING_API_GETLIST(1);
	int count = ring_list_getsize(str_list);

	char **arr = (char **)ring_state_calloc(ctx->ring_state, 1, sizeof(char *) * (count + 1));
	if (!arr) {
		RING_API_ERROR("ffi_string_array: out of memory");
		return;
	}

	for (int i = 1; i <= count; i++) {
		if (ring_list_isstring(str_list, i)) {
			const char *raw = ring_list_getstring(str_list, i);
			arr[i - 1] = ffi_string_new(ctx, raw);
			if (!arr[i - 1]) {
				ring_state_free(ctx->ring_state, arr);
				RING_API_ERROR("ffi_string_array: out of memory");
				return;
			}
			ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, arr[i - 1],
											  ffi_gc_free_ptr);
		} else {
			arr[i - 1] = NULL;
		}
	}
	arr[count] = NULL;

	ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, arr, ffi_gc_free_ptr);
	RING_API_RETCPOINTER(arr, "FFI_Ptr");
}

#ifndef _WIN32
static uint32_t utf8_decode_one(const unsigned char **p)
{
	const unsigned char *s = *p;
	unsigned char c = s[0];
	if (c < 0x80) {
		*p = s + 1;
		return c;
	}
	if ((c & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
		uint32_t cp = ((uint32_t)(c & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
		if (cp >= 0x80) {
			*p = s + 2;
			return cp;
		}
	} else if ((c & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
		uint32_t cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) |
					  (uint32_t)(s[2] & 0x3F);
		if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
			*p = s + 3;
			return cp;
		}
	} else if ((c & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 &&
			   (s[3] & 0xC0) == 0x80) {
		uint32_t cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) |
					  ((uint32_t)(s[2] & 0x3F) << 6) | (uint32_t)(s[3] & 0x3F);
		if (cp >= 0x10000 && cp <= 0x10FFFF) {
			*p = s + 4;
			return cp;
		}
	}
	*p = s + 1;
	return 0xFFFD;
}

static size_t utf8_encode_one(uint32_t cp, char out[4])
{
	if (cp < 0x80) {
		out[0] = (char)cp;
		return 1;
	} else if (cp < 0x800) {
		out[0] = (char)(0xC0 | (cp >> 6));
		out[1] = (char)(0x80 | (cp & 0x3F));
		return 2;
	} else if (cp < 0x10000) {
		out[0] = (char)(0xE0 | (cp >> 12));
		out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
		out[2] = (char)(0x80 | (cp & 0x3F));
		return 3;
	} else if (cp <= 0x10FFFF) {
		out[0] = (char)(0xF0 | (cp >> 18));
		out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
		out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
		out[3] = (char)(0x80 | (cp & 0x3F));
		return 4;
	}
	out[0] = (char)0xEF;
	out[1] = (char)0xBF;
	out[2] = (char)0xBD;
	return 3;
}
#endif

RING_FUNC(ring_cffi_wstring)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_wstring(str) expects a string");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *str = RING_API_GETSTRING(1);

#ifdef _WIN32
	size_t len = strlen(str);
	int wlen = MultiByteToWideChar(CP_UTF8, 0, str, (int)len, NULL, 0);
	if (wlen == 0 && len > 0) {
		RING_API_ERROR("ffi_wstring: conversion failed");
		return;
	}
	wchar_t *wbuf = (wchar_t *)ring_state_calloc(ctx->ring_state, 1, sizeof(wchar_t) * (wlen + 1));
	if (!wbuf) {
		RING_API_ERROR("ffi_wstring: out of memory");
		return;
	}
	if (wlen > 0)
		MultiByteToWideChar(CP_UTF8, 0, str, (int)len, wbuf, wlen);
	wbuf[wlen] = L'\0';
#else
	const unsigned char *p = (const unsigned char *)str;
	size_t wlen = 0;
	while (*p) {
		uint32_t cp = utf8_decode_one(&p);
		wlen += (sizeof(wchar_t) == 2 && cp > 0xFFFF) ? 2 : 1;
	}
	wchar_t *wbuf = (wchar_t *)ring_state_calloc(ctx->ring_state, 1, sizeof(wchar_t) * (wlen + 1));
	if (!wbuf) {
		RING_API_ERROR("ffi_wstring: out of memory");
		return;
	}
	p = (const unsigned char *)str;
	size_t idx = 0;
	while (*p) {
		uint32_t cp = utf8_decode_one(&p);
		if (sizeof(wchar_t) == 2 && cp > 0xFFFF) {
			cp -= 0x10000;
			wbuf[idx++] = (wchar_t)(0xD800 + (cp >> 10));
			wbuf[idx++] = (wchar_t)(0xDC00 + (cp & 0x3FF));
		} else {
			wbuf[idx++] = (wchar_t)cp;
		}
	}
	wbuf[idx] = L'\0';
#endif

	RING_API_RETMANAGEDCPOINTER(wbuf, "FFI_Ptr", ffi_gc_free_ptr);
}

RING_FUNC(ring_cffi_wtostring)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_wtostring(ptr) expects a pointer");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	wchar_t *wptr = (wchar_t *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!wptr) {
		RING_API_RETSTRING("");
		return;
	}

#ifdef _WIN32
	int mblen = WideCharToMultiByte(CP_UTF8, 0, wptr, -1, NULL, 0, NULL, NULL);
	if (mblen == 0) {
		RING_API_RETSTRING("");
		return;
	}
	char *buf = (char *)ring_state_malloc(ctx->ring_state, mblen);
	if (!buf)
		return;
	WideCharToMultiByte(CP_UTF8, 0, wptr, -1, buf, mblen, NULL, NULL);
	RING_API_RETSTRING(buf);
	ring_state_free(ctx->ring_state, buf);
#else
	size_t mblen = 0;
	for (size_t i = 0; wptr[i] != L'\0'; i++) {
		uint32_t cp = (uint32_t)wptr[i];
		if (sizeof(wchar_t) == 2 && cp >= 0xD800 && cp <= 0xDBFF &&
			wptr[i + 1] >= 0xDC00 && wptr[i + 1] <= 0xDFFF) {
			cp = 0x10000 + (((cp - 0xD800) << 10) | ((uint32_t)wptr[i + 1] - 0xDC00));
			i++;
		} else if (sizeof(wchar_t) == 2 && cp >= 0xD800 && cp <= 0xDFFF) {
			cp = 0xFFFD;
		}
		char tmp[4];
		mblen += utf8_encode_one(cp, tmp);
	}
	char *buf = (char *)ring_state_malloc(ctx->ring_state, mblen + 1);
	if (!buf)
		return;
	size_t off = 0;
	for (size_t i = 0; wptr[i] != L'\0'; i++) {
		uint32_t cp = (uint32_t)wptr[i];
		if (sizeof(wchar_t) == 2 && cp >= 0xD800 && cp <= 0xDBFF &&
			wptr[i + 1] >= 0xDC00 && wptr[i + 1] <= 0xDFFF) {
			cp = 0x10000 + (((cp - 0xD800) << 10) | ((uint32_t)wptr[i + 1] - 0xDC00));
			i++;
		} else if (sizeof(wchar_t) == 2 && cp >= 0xD800 && cp <= 0xDFFF) {
			cp = 0xFFFD;
		}
		off += utf8_encode_one(cp, buf + off);
	}
	buf[off] = '\0';
	RING_API_RETSTRING(buf);
	ring_state_free(ctx->ring_state, buf);
#endif
}

RING_FUNC(ring_cffi_get)
{
	if (RING_API_PARACOUNT < 2) {
		RING_API_ERROR("ffi_get(ptr, type [, index]) requires at least 2 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_get: ptr must be a pointer, type must be a string");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_get: null pointer");
		return;
	}

	const char *ptr_type = ring_list_getstring(pList, RING_CPOINTER_TYPE);
	FFI_TypeKind bf_kind;
	int bf_off, bf_w;
	if (ffi_parse_bitfield_tag(ptr_type, &bf_kind, &bf_off, &bf_w)) {
		ffi_read_bitfield((VM *)pPointer, ctx, ptr, bf_kind, bf_off, bf_w);
		return;
	}

	const char *type_str = RING_API_GETSTRING(2);
	FFI_Type *type = ffi_type_parse(ctx, type_str);
	if (!type) {
		RING_API_ERROR("ffi_get: unknown type");
		return;
	}

	size_t index = 0;
	if (RING_API_PARACOUNT >= 3 && RING_API_ISNUMBER(3)) {
		index = (size_t)RING_API_GETNUMBER(3);
	}

	void *elem_ptr = (char *)ptr + (index * type->size);

	if (ffi_is_int128(type->kind)) {
		char buf[64];
		ffi_format_i128(buf, sizeof(buf), elem_ptr, type->kind == FFI_KIND_UINT128);
		RING_API_RETSTRING(buf);
	} else if (ffi_kind_is_aggregate(type->kind)) {
		RING_API_ERROR("ffi_get: complex/struct/union types are not scalar; read "
					   "components at their byte offsets (or use a by-value call)");
	} else if (type->kind == FFI_KIND_STRING && type->pointer_depth == 0) {
		char *str_val = *(char **)elem_ptr;
		if (str_val)
			ring_vm_api_retstring((VM *)pPointer, str_val);
		else
			ring_vm_api_retcpointer((VM *)pPointer, NULL, "FFI_Ptr");
	} else if (FFI_IS_POINTER_TYPE(type)) {
		void *val = *(void **)elem_ptr;
		RING_API_RETCPOINTER(val, "FFI_Ptr");
	} else {
		ffi_ret_value((VM *)pPointer, elem_ptr, type);
	}
}

static FFI_OwnedString *ffi_find_owned_string(FFI_Context *ctx, void *slot)
{
	for (size_t i = 0; i < ctx->owned_string_count; i++) {
		if (ctx->owned_strings[i].slot == slot)
			return &ctx->owned_strings[i];
	}
	return NULL;
}

static FFI_OwnedString *ffi_add_owned_string(FFI_Context *ctx, void *slot)
{
	if (ctx->owned_string_count >= ctx->owned_string_cap) {
		size_t new_cap = ctx->owned_string_cap == 0 ? 8 : ctx->owned_string_cap * 2;
		size_t old_size = sizeof(FFI_OwnedString) * ctx->owned_string_cap;
		size_t new_size = sizeof(FFI_OwnedString) * new_cap;
		FFI_OwnedString *new_arr;
		if (ctx->owned_strings)
			new_arr = (FFI_OwnedString *)ring_state_realloc(ctx->ring_state, ctx->owned_strings,
															old_size, new_size);
		else
			new_arr = (FFI_OwnedString *)ring_state_malloc(ctx->ring_state, new_size);
		if (!new_arr)
			return NULL;
		ctx->owned_strings = new_arr;
		ctx->owned_string_cap = new_cap;
	}
	FFI_OwnedString *rec = &ctx->owned_strings[ctx->owned_string_count++];
	rec->slot = slot;
	rec->buf = NULL;
	rec->cap = 0;
	return rec;
}

RING_FUNC(ring_cffi_set)
{
	if (RING_API_PARACOUNT < 3) {
		RING_API_ERROR("ffi_set(ptr, type, value [, index]) requires at least "
					   "3 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_set: ptr must be a pointer, type must be a string");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_set: null pointer");
		return;
	}

	const char *ptr_type = ring_list_getstring(pList, RING_CPOINTER_TYPE);
	FFI_TypeKind bf_kind;
	int bf_off, bf_w;
	if (ffi_parse_bitfield_tag(ptr_type, &bf_kind, &bf_off, &bf_w)) {
		uint64_t new_val = 0;
		if (RING_API_ISNUMBER(3)) {
			new_val = (uint64_t)(int64_t)RING_API_GETNUMBER(3);
		} else if (RING_API_ISSTRING(3)) {
			new_val = (uint64_t)strtoull(RING_API_GETSTRING(3), NULL, 10);
		}
		ffi_write_bitfield((VM *)pPointer, ctx, ptr, bf_kind, bf_off, bf_w, new_val);
		return;
	}

	const char *type_str = RING_API_GETSTRING(2);
	FFI_Type *type = ffi_type_parse(ctx, type_str);
	if (!type) {
		RING_API_ERROR("ffi_set: unknown type");
		return;
	}

	size_t index = 0;
	if (RING_API_PARACOUNT >= 4 && RING_API_ISNUMBER(4)) {
		index = (size_t)RING_API_GETNUMBER(4);
	}

	void *elem_ptr = (char *)ptr + (index * type->size);

	if (ffi_is_int128(type->kind)) {
		if (RING_API_ISSTRING(3)) {
			if (!ffi_parse_i128(RING_API_GETSTRING(3), elem_ptr, type->kind == FFI_KIND_UINT128)) {
				RING_API_ERROR("ffi_set: invalid or out-of-range int128 value");
				return;
			}
		} else {
			RING_API_ERROR("ffi_set: int128 values must be strings");
		}
	} else if (ffi_kind_is_aggregate(type->kind)) {
		RING_API_ERROR("ffi_set: complex/struct/union types are not scalar; write "
					   "components at their byte offsets");
	} else if (FFI_IS_POINTER_TYPE(type)) {
		void *val = NULL;
		if (RING_API_ISCPOINTER(3)) {
			List *valList = RING_API_GETLIST(3);
			val = ring_list_getpointer(valList, RING_CPOINTER_POINTER);
			const char *val_type = ring_list_getstring(valList, RING_CPOINTER_TYPE);
			if (val_type && strcmp(val_type, "FFI_Callback") == 0 && val)
				val = ((FFI_Callback *)val)->code_ptr;
		} else if (RING_API_ISSTRING(3)) {
			const char *raw_str = RING_API_GETSTRING(3);
			FFI_OwnedString *owned = ffi_find_owned_string(ctx, elem_ptr);
			if (!owned) {
				owned = ffi_add_owned_string(ctx, elem_ptr);
				if (!owned) {
					RING_API_ERROR("ffi_set: out of memory tracking string");
					return;
				}
			}
			if (!ffi_cstring_store(ctx->ring_state, raw_str, &owned->buf, &owned->cap)) {
				RING_API_ERROR("ffi_set: out of memory allocating string");
				return;
			}
			val = (void *)owned->buf;
		} else if (RING_API_ISNUMBER(3) && RING_API_GETNUMBER(3) == 0) {
			val = NULL;
		} else {
			RING_API_ERROR("ffi_set: pointer field requires a pointer, string, or 0");
			return;
		}
		*(void **)elem_ptr = val;
	} else if (RING_API_ISNUMBER(3)) {
		double val = RING_API_GETNUMBER(3);
		ffi_write_typed_value(elem_ptr, type, val);
	} else if (RING_API_ISSTRING(3) && ffi_is_64bit_int(type->kind)) {
		if (!ffi_parse_i64(RING_API_GETSTRING(3), elem_ptr,
						   ffi_is_unsigned_64bit_int(type->kind))) {
			RING_API_ERROR("ffi_set: invalid or out-of-range 64-bit integer string value");
			return;
		}
	} else if (RING_API_ISSTRING(3) && type->kind == FFI_KIND_LONGDOUBLE) {
		if (!ffi_parse_ld(RING_API_GETSTRING(3), (long double *)elem_ptr)) {
			RING_API_ERROR("ffi_set: invalid long double string value");
			return;
		}
	} else {
		RING_API_ERROR("ffi_set: value type not supported");
		return;
	}
}

RING_FUNC(ring_cffi_get_i64)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_get_i64(ptr [, index [, is_unsigned]]) expects a pointer");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_get_i64: null pointer");
		return;
	}

	size_t index = 0;
	bool is_unsigned = false;
	if (RING_API_PARACOUNT >= 2 && RING_API_ISNUMBER(2)) {
		index = (size_t)RING_API_GETNUMBER(2);
	}
	if (RING_API_PARACOUNT >= 3 && RING_API_ISNUMBER(3)) {
		is_unsigned = RING_API_GETNUMBER(3) != 0;
	}

	char buf[64];
	if (is_unsigned)
		snprintf(buf, sizeof(buf), "%llu", (unsigned long long)((uint64_t *)ptr)[index]);
	else
		snprintf(buf, sizeof(buf), "%lld", (long long)((int64_t *)ptr)[index]);
	RING_API_RETSTRING(buf);
}

RING_FUNC(ring_cffi_set_i64)
{
	if (RING_API_PARACOUNT < 2 || !RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR(
			"ffi_set_i64(ptr, value_str [, index [, is_unsigned]]) expects pointer and string");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_set_i64: null pointer");
		return;
	}

	const char *val_str = RING_API_GETSTRING(2);
	size_t index = 0;
	bool is_unsigned = false;
	if (RING_API_PARACOUNT >= 3 && RING_API_ISNUMBER(3)) {
		index = (size_t)RING_API_GETNUMBER(3);
	}
	if (RING_API_PARACOUNT >= 4 && RING_API_ISNUMBER(4)) {
		is_unsigned = RING_API_GETNUMBER(4) != 0;
	}

	if (!ffi_parse_i64(val_str, (char *)ptr + index * sizeof(uint64_t), is_unsigned)) {
		RING_API_ERROR("ffi_set_i64: invalid or out-of-range 64-bit integer value");
		return;
	}
}

RING_FUNC(ring_cffi_get_i128)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_get_i128(ptr [, index [, is_unsigned]]) expects a pointer");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_get_i128: null pointer");
		return;
	}

	size_t index = 0;
	bool is_unsigned = false;
	if (RING_API_PARACOUNT >= 2 && RING_API_ISNUMBER(2)) {
		index = (size_t)RING_API_GETNUMBER(2);
	}
	if (RING_API_PARACOUNT >= 3 && RING_API_ISNUMBER(3)) {
		is_unsigned = RING_API_GETNUMBER(3) != 0;
	}

	char buf[64];
	ffi_format_i128(buf, sizeof(buf), (char *)ptr + index * 16, is_unsigned);
	RING_API_RETSTRING(buf);
}

RING_FUNC(ring_cffi_set_i128)
{
	if (RING_API_PARACOUNT < 2 || !RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_set_i128(ptr, value_str [, index [, is_unsigned]]) expects "
					   "pointer and string");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_set_i128: null pointer");
		return;
	}

	const char *val_str = RING_API_GETSTRING(2);
	size_t index = 0;
	bool is_unsigned = false;
	if (RING_API_PARACOUNT >= 3 && RING_API_ISNUMBER(3)) {
		index = (size_t)RING_API_GETNUMBER(3);
	}
	if (RING_API_PARACOUNT >= 4 && RING_API_ISNUMBER(4)) {
		is_unsigned = RING_API_GETNUMBER(4) != 0;
	}

	if (!ffi_parse_i128(val_str, (char *)ptr + index * 16, is_unsigned)) {
		RING_API_ERROR("ffi_set_i128: invalid or out-of-range int128 value");
		return;
	}
}

RING_FUNC(ring_cffi_get_ld)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_get_ld(ptr [, index]) expects a pointer");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	long double *ptr = (long double *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_get_ld: null pointer");
		return;
	}

	size_t index = 0;
	if (RING_API_PARACOUNT >= 2 && RING_API_ISNUMBER(2)) {
		index = (size_t)RING_API_GETNUMBER(2);
	}

	char buf[128];
	ffi_format_ld(buf, sizeof(buf), ptr[index]);
	RING_API_RETSTRING(buf);
}

RING_FUNC(ring_cffi_set_ld)
{
	if (RING_API_PARACOUNT < 2 || !RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_set_ld(ptr, value_str [, index]) expects pointer and string");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	long double *ptr = (long double *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_set_ld: null pointer");
		return;
	}

	const char *val_str = RING_API_GETSTRING(2);
	size_t index = 0;
	if (RING_API_PARACOUNT >= 3 && RING_API_ISNUMBER(3)) {
		index = (size_t)RING_API_GETNUMBER(3);
	}

	if (!ffi_parse_ld(val_str, &ptr[index])) {
		RING_API_ERROR("ffi_set_ld: invalid long double string value");
		return;
	}
}

RING_FUNC(ring_cffi_deref)
{
	if (RING_API_PARACOUNT < 1) {
		RING_API_ERROR("ffi_deref(ptr [, type]) expects at least 1 parameter");
		return;
	}

	if (!RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_deref: parameter must be a pointer");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_RETCPOINTER(NULL, "FFI_Ptr");
		return;
	}

	if (RING_API_PARACOUNT >= 2 && RING_API_ISSTRING(2)) {
		const char *type_str = RING_API_GETSTRING(2);
		FFI_Type *type = ffi_type_parse(ctx, type_str);
		if (!type) {
			RING_API_ERROR("ffi_deref: unknown type");
			return;
		}

		if (ffi_is_int128(type->kind)) {
			char buf[64];
			ffi_format_i128(buf, sizeof(buf), ptr, type->kind == FFI_KIND_UINT128);
			RING_API_RETSTRING(buf);
		} else if (ffi_kind_is_aggregate(type->kind)) {
			RING_API_ERROR("ffi_deref: complex/struct/union types are not scalar");
		} else if (type->kind == FFI_KIND_STRING && type->pointer_depth == 0) {
			char *str_val = *(char **)ptr;
			if (str_val)
				RING_API_RETSTRING(str_val);
			else
				RING_API_RETCPOINTER(NULL, "FFI_Ptr");
		} else if (FFI_IS_POINTER_TYPE(type)) {
			void *derefed = *(void **)ptr;
			RING_API_RETCPOINTER(derefed, "FFI_Ptr");
		} else {
			ffi_ret_value((VM *)pPointer, ptr, type);
		}
	} else {
		void *derefed = *(void **)ptr;
		RING_API_RETCPOINTER(derefed, "FFI_Ptr");
	}
}
