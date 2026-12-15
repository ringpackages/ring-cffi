/*
 * RingCFFI - Primitive types, type parsing, sizeof, and type cache
 * Author: Youssef Saeed <youssefelkholey@gmail.com>
 * Copyright (c) 2026
 */

#include "ring_cffi_internal.h"

static ffi_type *ffi_get_primitive_type(FFI_TypeKind kind)
{
	switch (kind) {
	case FFI_KIND_VOID:
		return &ffi_type_void;
	case FFI_KIND_INT8:
		return &ffi_type_sint8;
	case FFI_KIND_UINT8:
		return &ffi_type_uint8;
	case FFI_KIND_INT16:
		return &ffi_type_sint16;
	case FFI_KIND_UINT16:
		return &ffi_type_uint16;
	case FFI_KIND_INT32:
		return &ffi_type_sint32;
	case FFI_KIND_UINT32:
		return &ffi_type_uint32;
	case FFI_KIND_INT64:
		return &ffi_type_sint64;
	case FFI_KIND_UINT64:
		return &ffi_type_uint64;
	case FFI_KIND_FLOAT:
		return &ffi_type_float;
	case FFI_KIND_DOUBLE:
		return &ffi_type_double;
	case FFI_KIND_LONGDOUBLE:
		return &ffi_type_longdouble;
	case FFI_KIND_STRING:
	case FFI_KIND_POINTER:
		return &ffi_type_pointer;
	case FFI_KIND_BOOL:
		return &ffi_type_uint8;
	case FFI_KIND_CHAR:
		return &ffi_type_schar;
	case FFI_KIND_SCHAR:
		return &ffi_type_schar;
	case FFI_KIND_UCHAR:
		return &ffi_type_uchar;
	case FFI_KIND_SHORT:
		return &ffi_type_sshort;
	case FFI_KIND_USHORT:
		return &ffi_type_ushort;
	case FFI_KIND_INT:
		return &ffi_type_sint;
	case FFI_KIND_UINT:
		return &ffi_type_uint;
	case FFI_KIND_LONG:
		return &ffi_type_slong;
	case FFI_KIND_ULONG:
		return &ffi_type_ulong;
	case FFI_KIND_LONGLONG:
		return &ffi_type_sint64;
	case FFI_KIND_ULONGLONG:
		return &ffi_type_uint64;
	case FFI_KIND_SIZE_T:
		return (sizeof(size_t) == 8) ? &ffi_type_uint64 : &ffi_type_uint32;
	case FFI_KIND_SSIZE_T:
		return (sizeof(size_t) == 8) ? &ffi_type_sint64 : &ffi_type_sint32;
	case FFI_KIND_PTRDIFF_T:
		return (sizeof(ptrdiff_t) == 8) ? &ffi_type_sint64 : &ffi_type_sint32;
	case FFI_KIND_INTPTR_T:
		return (sizeof(intptr_t) == 8) ? &ffi_type_sint64 : &ffi_type_sint32;
	case FFI_KIND_UINTPTR_T:
		return (sizeof(uintptr_t) == 8) ? &ffi_type_uint64 : &ffi_type_uint32;
	case FFI_KIND_WCHAR_T:
		if (sizeof(wchar_t) == 2)
			return &ffi_type_uint16;
		else
			return &ffi_type_uint32;
#ifdef FFI_TARGET_HAS_COMPLEX_TYPE
	case FFI_KIND_COMPLEX_FLOAT:
		return &ffi_type_complex_float;
	case FFI_KIND_COMPLEX_DOUBLE:
		return &ffi_type_complex_double;
	case FFI_KIND_COMPLEX_LONGDOUBLE:
		return &ffi_type_complex_longdouble;
#endif
#ifdef FFI_TARGET_HAS_INT128
	case FFI_KIND_INT128:
		return &ffi_type_sint128;
	case FFI_KIND_UINT128:
		return &ffi_type_uint128;
#endif
	default:
		return &ffi_type_void;
	}
}

size_t ffi_get_primitive_size(FFI_TypeKind kind)
{
	switch (kind) {
	case FFI_KIND_VOID:
		return 0;
	case FFI_KIND_INT8:
	case FFI_KIND_UINT8:
	case FFI_KIND_BOOL:
	case FFI_KIND_CHAR:
	case FFI_KIND_SCHAR:
	case FFI_KIND_UCHAR:
		return 1;
	case FFI_KIND_INT16:
	case FFI_KIND_UINT16:
	case FFI_KIND_SHORT:
	case FFI_KIND_USHORT:
		return 2;
	case FFI_KIND_INT32:
	case FFI_KIND_UINT32:
	case FFI_KIND_INT:
	case FFI_KIND_UINT:
		return 4;
	case FFI_KIND_INT64:
	case FFI_KIND_UINT64:
	case FFI_KIND_LONGLONG:
	case FFI_KIND_ULONGLONG:
		return 8;
	case FFI_KIND_SIZE_T:
		return sizeof(size_t);
	case FFI_KIND_SSIZE_T:
	case FFI_KIND_PTRDIFF_T:
		return sizeof(ptrdiff_t);
	case FFI_KIND_INTPTR_T:
	case FFI_KIND_UINTPTR_T:
		return sizeof(intptr_t);
	case FFI_KIND_FLOAT:
		return sizeof(float);
	case FFI_KIND_DOUBLE:
		return sizeof(double);
	case FFI_KIND_LONGDOUBLE:
		return sizeof(long double);
	case FFI_KIND_LONG:
		return sizeof(long);
	case FFI_KIND_ULONG:
		return sizeof(unsigned long);
	case FFI_KIND_STRING:
	case FFI_KIND_POINTER:
		return sizeof(void *);
	case FFI_KIND_WCHAR_T:
		return sizeof(wchar_t);
#ifdef FFI_TARGET_HAS_COMPLEX_TYPE
	case FFI_KIND_COMPLEX_FLOAT:
		return 2 * sizeof(float);
	case FFI_KIND_COMPLEX_DOUBLE:
		return 2 * sizeof(double);
	case FFI_KIND_COMPLEX_LONGDOUBLE:
		return 2 * sizeof(long double);
#endif
#ifdef FFI_TARGET_HAS_INT128
	case FFI_KIND_INT128:
	case FFI_KIND_UINT128:
		return 16;
#endif
	default:
		return 0;
	}
}

bool ffi_is_64bit_int(FFI_TypeKind kind)
{
	switch (kind) {
	case FFI_KIND_INT64:
	case FFI_KIND_UINT64:
	case FFI_KIND_LONGLONG:
	case FFI_KIND_ULONGLONG:
		return true;
	case FFI_KIND_SIZE_T:
	case FFI_KIND_SSIZE_T:
	case FFI_KIND_PTRDIFF_T:
	case FFI_KIND_INTPTR_T:
	case FFI_KIND_UINTPTR_T:
		return sizeof(void *) == 8;
	case FFI_KIND_LONG:
	case FFI_KIND_ULONG:
		return sizeof(long) == 8;
	default:
		return false;
	}
}

bool ffi_is_unsigned_64bit_int(FFI_TypeKind kind)
{
	return kind == FFI_KIND_UINT64 || kind == FFI_KIND_ULONGLONG ||
		   (kind == FFI_KIND_SIZE_T && sizeof(size_t) == 8) ||
		   (kind == FFI_KIND_UINTPTR_T && sizeof(uintptr_t) == 8) ||
		   (kind == FFI_KIND_ULONG && sizeof(unsigned long) == 8);
}

bool ffi_parse_i64(const char *s, void *out, bool is_unsigned)
{
	if (!s || !out)
		return false;
	const char *p = s;
	while (isspace((unsigned char)*p))
		p++;
	if (!*p)
		return false;
	if (is_unsigned && *p == '-')
		return false;

	char *end = NULL;
	errno = 0;
	if (is_unsigned) {
		unsigned long long v = strtoull(p, &end, 10);
		if (end == p || errno == ERANGE)
			return false;
		while (isspace((unsigned char)*end))
			end++;
		if (*end != '\0')
			return false;
		*(uint64_t *)out = (uint64_t)v;
	} else {
		long long v = strtoll(p, &end, 10);
		if (end == p || errno == ERANGE)
			return false;
		while (isspace((unsigned char)*end))
			end++;
		if (*end != '\0')
			return false;
		*(int64_t *)out = (int64_t)v;
	}
	return true;
}

bool ffi_is_int128(FFI_TypeKind kind)
{
	return kind == FFI_KIND_INT128 || kind == FFI_KIND_UINT128;
}

/* Aggregate kinds travel through the by-value struct/union blob machinery
   (ret_buf staging, callback byte copies). Complex types are aggregates
   with a Ring [re, im] representation on top. */
bool ffi_kind_is_aggregate(FFI_TypeKind kind)
{
	switch (kind) {
	case FFI_KIND_STRUCT:
	case FFI_KIND_UNION:
	case FFI_KIND_COMPLEX_FLOAT:
	case FFI_KIND_COMPLEX_DOUBLE:
	case FFI_KIND_COMPLEX_LONGDOUBLE:
		return true;
	default:
		return false;
	}
}

static bool ffi_type_contains_pointer_depth(FFI_Type *type, int depth)
{
	if (!type || depth > 32)
		return false;

	/* FFI_KIND_STRING with depth 0 is copied into a Ring string by
	   ffi_push_to_ring; deeper string pointers stay cpointers. */
	if (type->kind == FFI_KIND_POINTER)
		return true;
	if (type->kind == FFI_KIND_STRING)
		return type->pointer_depth > 0;

	FFI_StructField *fields = NULL;
	if (type->kind == FFI_KIND_STRUCT && type->info.struct_type)
		fields = type->info.struct_type->fields;
	else if (type->kind == FFI_KIND_UNION && type->info.union_type)
		fields = type->info.union_type->fields;

	for (FFI_StructField *field = fields; field; field = field->next) {
		if (field->type && ffi_type_contains_pointer_depth(field->type, depth + 1))
			return true;
	}
	return false;
}

bool ffi_type_contains_pointer(FFI_Type *type)
{
	return ffi_type_contains_pointer_depth(type, 0);
}

bool ffi_abi_parse(const char *name, ffi_abi *out)
{
	if (!name || !*name) {
		*out = FFI_DEFAULT_ABI;
		return true;
	}
	if (strcmp(name, "default") == 0) {
		*out = FFI_DEFAULT_ABI;
		return true;
	}

#if defined(__i386__) || defined(_M_IX86)
	if (strcmp(name, "sysv") == 0 || strcmp(name, "cdecl") == 0) {
		*out = FFI_SYSV;
		return true;
	}
#ifdef FFI_STDCALL
	if (strcmp(name, "stdcall") == 0) {
		*out = FFI_STDCALL;
		return true;
	}
#endif
#ifdef FFI_THISCALL
	if (strcmp(name, "thiscall") == 0) {
		*out = FFI_THISCALL;
		return true;
	}
#endif
#ifdef FFI_FASTCALL
	if (strcmp(name, "fastcall") == 0) {
		*out = FFI_FASTCALL;
		return true;
	}
#endif
#ifdef FFI_MS_CDECL
	if (strcmp(name, "ms_cdecl") == 0) {
		*out = FFI_MS_CDECL;
		return true;
	}
#endif
#elif defined(__x86_64__) || defined(_M_X64)
#if defined(X86_64) && !defined(X86_WIN64)
	if (strcmp(name, "sysv") == 0 || strcmp(name, "unix64") == 0) {
		*out = FFI_UNIX64;
		return true;
	}
#endif
#if defined(X86_64) || defined(X86_WIN64)
	if (strcmp(name, "win64") == 0) {
		*out = FFI_WIN64;
		return true;
	}
	if (strcmp(name, "gnuw64") == 0) {
		*out = FFI_GNUW64;
		return true;
	}
#endif
#elif defined(__aarch64__) || defined(_M_ARM64)
	if (strcmp(name, "sysv") == 0) {
		*out = FFI_SYSV;
		return true;
	}
	if (strcmp(name, "win64") == 0) {
		*out = FFI_WIN64;
		return true;
	}
#elif defined(__arm__) || defined(_M_ARM)
	if (strcmp(name, "sysv") == 0) {
		*out = FFI_SYSV;
		return true;
	}
#ifdef FFI_VFP
	if (strcmp(name, "vfp") == 0) {
		*out = FFI_VFP;
		return true;
	}
#endif
#endif

	return false;
}

FFI_Type *ffi_type_primitive(FFI_Context *ctx, FFI_TypeKind kind)
{
	FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
	if (!type)
		return NULL;

	memset(type, 0, sizeof(FFI_Type));
	type->kind = kind;
	type->ffi_type_ptr = ffi_get_primitive_type(kind);
	type->size = type->ffi_type_ptr->size;
	type->alignment = type->ffi_type_ptr->alignment;
	type->pointer_depth = 0;

	ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, type, ffi_gc_free_type);
	return type;
}

FFI_Type *ffi_type_ptr(FFI_Context *ctx, FFI_Type *base)
{
	FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
	if (!type)
		return NULL;

	memset(type, 0, sizeof(FFI_Type));
	type->kind = FFI_KIND_POINTER;
	type->ffi_type_ptr = ffi_get_primitive_type(FFI_KIND_POINTER);
	type->size = sizeof(void *);
	type->alignment = sizeof(void *);
	type->pointer_depth = base ? base->pointer_depth + 1 : 1;
	type->info.pointed_type = base;

	ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, type, ffi_gc_free_type);
	return type;
}

size_t ffi_sizeof(FFI_Type *type) { return type ? type->size : 0; }

RING_FUNC(ring_cffi_sizeof)
{
	if (RING_API_PARACOUNT != 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_sizeof(type) expects a type name string");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *type_name = RING_API_GETSTRING(1);

	FFI_Type *type = ffi_type_parse(ctx, type_name);
	if (!type) {
		RING_API_ERROR("Unknown type");
		return;
	}

	RING_API_RETNUMBER((double)ffi_sizeof(type));
}

static FFI_TypeKind parse_type_kind(const char *name)
{
	if (strcmp(name, "void") == 0)
		return FFI_KIND_VOID;

	if (strcmp(name, "char") == 0)
		return FFI_KIND_CHAR;
	if (strcmp(name, "signed char") == 0 || strcmp(name, "schar") == 0)
		return FFI_KIND_SCHAR;
	if (strcmp(name, "unsigned char") == 0 || strcmp(name, "uchar") == 0)
		return FFI_KIND_UCHAR;

	if (strcmp(name, "short") == 0 || strcmp(name, "short int") == 0 ||
		strcmp(name, "signed short") == 0)
		return FFI_KIND_SHORT;
	if (strcmp(name, "unsigned short") == 0 || strcmp(name, "ushort") == 0 ||
		strcmp(name, "unsigned short int") == 0)
		return FFI_KIND_USHORT;

	if (strcmp(name, "int") == 0 || strcmp(name, "signed") == 0 || strcmp(name, "signed int") == 0)
		return FFI_KIND_INT;
	if (strcmp(name, "unsigned int") == 0 || strcmp(name, "unsigned") == 0 ||
		strcmp(name, "uint") == 0)
		return FFI_KIND_UINT;

	if (strcmp(name, "long") == 0 || strcmp(name, "long int") == 0 ||
		strcmp(name, "signed long") == 0)
		return FFI_KIND_LONG;
	if (strcmp(name, "unsigned long") == 0 || strcmp(name, "ulong") == 0 ||
		strcmp(name, "unsigned long int") == 0)
		return FFI_KIND_ULONG;

	if (strcmp(name, "long long") == 0 || strcmp(name, "long long int") == 0 ||
		strcmp(name, "signed long long") == 0)
		return FFI_KIND_LONGLONG;
	if (strcmp(name, "unsigned long long") == 0 || strcmp(name, "ulonglong") == 0 ||
		strcmp(name, "unsigned long long int") == 0)
		return FFI_KIND_ULONGLONG;

	if (strcmp(name, "float") == 0)
		return FFI_KIND_FLOAT;
	if (strcmp(name, "double") == 0)
		return FFI_KIND_DOUBLE;
	if (strcmp(name, "long double") == 0)
		return FFI_KIND_LONGDOUBLE;

	if (strcmp(name, "int8") == 0 || strcmp(name, "int8_t") == 0 || strcmp(name, "Sint8") == 0)
		return FFI_KIND_INT8;
	if (strcmp(name, "uint8") == 0 || strcmp(name, "uint8_t") == 0 || strcmp(name, "Uint8") == 0 ||
		strcmp(name, "byte") == 0)
		return FFI_KIND_UINT8;
	if (strcmp(name, "int16") == 0 || strcmp(name, "int16_t") == 0 || strcmp(name, "Sint16") == 0)
		return FFI_KIND_INT16;
	if (strcmp(name, "uint16") == 0 || strcmp(name, "uint16_t") == 0 || strcmp(name, "Uint16") == 0)
		return FFI_KIND_UINT16;
	if (strcmp(name, "int32") == 0 || strcmp(name, "int32_t") == 0 || strcmp(name, "Sint32") == 0)
		return FFI_KIND_INT32;
	if (strcmp(name, "uint32") == 0 || strcmp(name, "uint32_t") == 0 || strcmp(name, "Uint32") == 0)
		return FFI_KIND_UINT32;
	if (strcmp(name, "int64") == 0 || strcmp(name, "int64_t") == 0 || strcmp(name, "Sint64") == 0)
		return FFI_KIND_INT64;
	if (strcmp(name, "uint64") == 0 || strcmp(name, "uint64_t") == 0 || strcmp(name, "Uint64") == 0)
		return FFI_KIND_UINT64;

	if (strcmp(name, "size_t") == 0)
		return FFI_KIND_SIZE_T;
	if (strcmp(name, "ssize_t") == 0)
		return FFI_KIND_SSIZE_T;
	if (strcmp(name, "ptrdiff_t") == 0)
		return FFI_KIND_PTRDIFF_T;
	if (strcmp(name, "intptr_t") == 0)
		return FFI_KIND_INTPTR_T;
	if (strcmp(name, "uintptr_t") == 0)
		return FFI_KIND_UINTPTR_T;
	if (strcmp(name, "wchar_t") == 0)
		return FFI_KIND_WCHAR_T;
	if (strcmp(name, "bool") == 0 || strcmp(name, "_Bool") == 0)
		return FFI_KIND_BOOL;

	if (strcmp(name, "pointer") == 0 || strcmp(name, "void*") == 0 || strcmp(name, "ptr") == 0)
		return FFI_KIND_POINTER;
	if (strcmp(name, "char*") == 0 || strcmp(name, "string") == 0 || strcmp(name, "cstring") == 0)
		return FFI_KIND_STRING;

#ifdef FFI_TARGET_HAS_INT128
	if (strcmp(name, "__int128") == 0 || strcmp(name, "int128") == 0 ||
		strcmp(name, "signed __int128") == 0)
		return FFI_KIND_INT128;
	if (strcmp(name, "unsigned __int128") == 0 || strcmp(name, "unsigned int128") == 0 ||
		strcmp(name, "uint128") == 0)
		return FFI_KIND_UINT128;
#endif
#ifdef FFI_TARGET_HAS_COMPLEX_TYPE
	if (strcmp(name, "_Complex float") == 0 || strcmp(name, "complex float") == 0)
		return FFI_KIND_COMPLEX_FLOAT;
	if (strcmp(name, "_Complex double") == 0 || strcmp(name, "complex double") == 0)
		return FFI_KIND_COMPLEX_DOUBLE;
	if (strcmp(name, "_Complex long double") == 0 || strcmp(name, "complex long double") == 0)
		return FFI_KIND_COMPLEX_LONGDOUBLE;
#endif

	return FFI_KIND_UNKNOWN;
}

static void strip_trailing_qualifiers(char *p)
{
	size_t len = strlen(p);
	while (len > 0) {
		while (len > 0 && isspace((unsigned char)p[len - 1]))
			p[--len] = '\0';
		if (len >= 10 && strncmp(p + len - 10, "__restrict", 10) == 0 &&
			(len == 10 || (!isalnum((unsigned char)p[len - 11]) && p[len - 11] != '_'))) {
			len -= 10;
			p[len] = '\0';
		} else if (len >= 8 && strncmp(p + len - 8, "volatile", 8) == 0 &&
				   (len == 8 || (!isalnum((unsigned char)p[len - 9]) && p[len - 9] != '_'))) {
			len -= 8;
			p[len] = '\0';
		} else if (len >= 8 && strncmp(p + len - 8, "restrict", 8) == 0 &&
				   (len == 8 || (!isalnum((unsigned char)p[len - 9]) && p[len - 9] != '_'))) {
			len -= 8;
			p[len] = '\0';
		} else if (len >= 5 && strncmp(p + len - 5, "const", 5) == 0 &&
				   (len == 5 || (!isalnum((unsigned char)p[len - 6]) && p[len - 6] != '_'))) {
			len -= 5;
			p[len] = '\0';
		} else {
			break;
		}
	}
}

FFI_Type *ffi_type_parse(FFI_Context *ctx, const char *type_str)
{
	if (!ctx || !type_str)
		return NULL;

	/* Check the type cache first */
	if (ctx->type_cache) {
		FFI_Type *cached =
			(FFI_Type *)ring_hashtable_findpointer(ctx->type_cache, (char *)type_str);
		if (cached != NULL)
			return cached;
	}

	char *buf = (char *)ring_state_malloc(ctx->ring_state, strlen(type_str) + 1);
	if (!buf)
		return NULL;
	strcpy(buf, type_str);

	char *p = buf;
	while (*p && isspace((unsigned char)*p))
		p++;

	while (*p) {
		if (strncmp(p, "const", 5) == 0 && !isalnum((unsigned char)p[5]) && p[5] != '_')
			p += 5;
		else if (strncmp(p, "volatile", 8) == 0 && !isalnum((unsigned char)p[8]) && p[8] != '_')
			p += 8;
		else if (strncmp(p, "restrict", 8) == 0 && !isalnum((unsigned char)p[8]) && p[8] != '_')
			p += 8;
		else if (strncmp(p, "__restrict", 10) == 0 && !isalnum((unsigned char)p[10]) &&
				 p[10] != '_')
			p += 10;
		else
			break;
		while (*p && isspace((unsigned char)*p))
			p++;
	}

	int ptr_count = 0;
	strip_trailing_qualifiers(p);
	size_t plen = strlen(p);
	while (plen > 0) {
		while (plen > 0 && isspace((unsigned char)p[plen - 1]))
			p[--plen] = '\0';
		if (plen > 0 && p[plen - 1] == '*') {
			ptr_count++;
			p[--plen] = '\0';
			strip_trailing_qualifiers(p);
			plen = strlen(p);
		} else {
			break;
		}
	}

	if (strncmp(p, "struct", 6) == 0 && isspace((unsigned char)p[6])) {
		p += 6;
		while (*p && isspace((unsigned char)*p))
			p++;
	} else if (strncmp(p, "union", 5) == 0 && isspace((unsigned char)p[5])) {
		p += 5;
		while (*p && isspace((unsigned char)*p))
			p++;
	} else if (strncmp(p, "enum", 4) == 0 && isspace((unsigned char)p[4])) {
		p += 4;
		while (*p && isspace((unsigned char)*p))
			p++;
	}

	FFI_Type *base = NULL;
	FFI_TypeKind kind = parse_type_kind(p);
	if (kind == FFI_KIND_UNKNOWN && ctx->typedefs) {
		FFI_Type *td = (FFI_Type *)ring_hashtable_findpointer(ctx->typedefs, p);
		if (td) {
			/* Keep char* typedefs working as pointers when adding '*' */
			base = td;
		}
	}
	if (!base && kind == FFI_KIND_UNKNOWN) {
		FFI_StructType *st_lookup = (FFI_StructType *)ring_hashtable_findpointer(ctx->structs, p);
		if (st_lookup) {
			kind = FFI_KIND_STRUCT;
		} else {
			FFI_UnionType *ut_lookup = (FFI_UnionType *)ring_hashtable_findpointer(ctx->unions, p);
			if (ut_lookup) {
				kind = FFI_KIND_UNION;
			} else {
				FFI_EnumType *et_lookup = (FFI_EnumType *)ring_hashtable_findpointer(ctx->enums, p);
				if (et_lookup) {
					kind = FFI_KIND_ENUM;
				}
			}
		}
	}
	if (!base && kind == FFI_KIND_UNKNOWN) {
		ffi_set_error(ctx, "Unknown type: '%s'", type_str);
		ring_state_free(ctx->ring_state, buf);
		return NULL;
	}
	if (!base) {
		if (kind == FFI_KIND_STRUCT) {
			FFI_StructType *st_found = (FFI_StructType *)ring_hashtable_findpointer(ctx->structs, p);
			base = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
			if (!base) {
				ring_state_free(ctx->ring_state, buf);
				return NULL;
			}
			memset(base, 0, sizeof(FFI_Type));
			base->kind = FFI_KIND_STRUCT;
			base->info.struct_type = st_found;
			base->ffi_type_ptr = &st_found->ffi_type_def;
			base->size = st_found->size;
			base->alignment = st_found->alignment;
			ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, base, ffi_gc_free_type);
		} else if (kind == FFI_KIND_UNION) {
			FFI_UnionType *ut_found = (FFI_UnionType *)ring_hashtable_findpointer(ctx->unions, p);
			base = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
			if (!base) {
				ring_state_free(ctx->ring_state, buf);
				return NULL;
			}
			memset(base, 0, sizeof(FFI_Type));
			base->kind = FFI_KIND_UNION;
			base->info.union_type = ut_found;
			base->ffi_type_ptr = ut_found->ffi_elements ? &ut_found->ffi_type_def : &ffi_type_void;
			base->size = ut_found->size;
			base->alignment = ut_found->alignment;
			ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, base, ffi_gc_free_type);
		} else if (kind == FFI_KIND_ENUM) {
			FFI_EnumType *et_found = (FFI_EnumType *)ring_hashtable_findpointer(ctx->enums, p);
			base = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
			if (!base) {
				ring_state_free(ctx->ring_state, buf);
				return NULL;
			}
			memset(base, 0, sizeof(FFI_Type));
			base->kind = FFI_KIND_ENUM;
			base->info.enum_type = et_found;
			base->ffi_type_ptr = &ffi_type_sint;
			base->size = sizeof(int);
			base->alignment = sizeof(int);
			ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, base, ffi_gc_free_type);
		} else {
			base = ffi_type_primitive(ctx, kind);
		}
	}

	FFI_Type *result = base;
	if (ptr_count > 0 && result) {
		FFI_Type *ptr_type = base;
		for (int i = 0; i < ptr_count; i++) {
			ptr_type = ffi_type_ptr(ctx, ptr_type);
			if (!ptr_type) {
				result = NULL;
				break;
			}
		}
		result = ptr_type;
	}

	/* Store in cache */
	if (ctx->type_cache && result) {
		ffi_ht_set_ptr(ctx, ctx->type_cache, type_str, result);
	}

	ring_state_free(ctx->ring_state, buf);
	return result;
}

FFI_Type *ffi_type_parse_array(FFI_Context *ctx, const char *type_str, size_t *array_count)
{
	if (array_count)
		*array_count = 0;
	if (!ctx || !type_str)
		return NULL;

	ctx->error_msg[0] = '\0';
	char *buf = (char *)ring_state_malloc(ctx->ring_state, strlen(type_str) + 1);
	if (!buf) {
		ffi_set_error(ctx, "Out of memory parsing type");
		return NULL;
	}
	strcpy(buf, type_str);

	size_t total = 0;
	size_t len = strlen(buf);
	while (len > 0) {
		while (len > 0 && isspace((unsigned char)buf[len - 1]))
			buf[--len] = '\0';
		if (len == 0 || buf[len - 1] != ']')
			break;

		size_t open = len - 1;
		while (open > 0 && buf[open] != '[')
			open--;
		if (buf[open] != '[') {
			ffi_set_error(ctx, "Invalid array syntax in type '%s'", type_str);
			ring_state_free(ctx->ring_state, buf);
			return NULL;
		}

		size_t dim = 0;
		bool have_digit = false;
		for (size_t i = open + 1; i < len - 1; i++) {
			unsigned char c = (unsigned char)buf[i];
			if (isspace(c))
				continue;
			if (!isdigit(c)) {
				ffi_set_error(ctx, "Invalid array dimension in type '%s'", type_str);
				ring_state_free(ctx->ring_state, buf);
				return NULL;
			}
			have_digit = true;
			size_t d = (size_t)(c - '0');
			if (dim > (SIZE_MAX - d) / 10) {
				ffi_set_error(ctx, "Array dimension overflow in type '%s'", type_str);
				ring_state_free(ctx->ring_state, buf);
				return NULL;
			}
			dim = dim * 10 + d;
		}
		if (!have_digit || dim == 0) {
			ffi_set_error(ctx, "Invalid array dimension in type '%s'", type_str);
			ring_state_free(ctx->ring_state, buf);
			return NULL;
		}
		if (total == 0) {
			total = dim;
		} else {
			if (dim > SIZE_MAX / total) {
				ffi_set_error(ctx, "Array size overflow in type '%s'", type_str);
				ring_state_free(ctx->ring_state, buf);
				return NULL;
			}
			total *= dim;
		}
		buf[open] = '\0';
		len = open;
	}

	while (len > 0 && isspace((unsigned char)buf[len - 1]))
		buf[--len] = '\0';
	if (len == 0 || strchr(buf, '[') || strchr(buf, ']')) {
		ffi_set_error(ctx, "Invalid array syntax in type '%s'", type_str);
		ring_state_free(ctx->ring_state, buf);
		return NULL;
	}

	FFI_Type *type = ffi_type_parse(ctx, buf);
	if (!type) {
		if (ctx->error_msg[0] == '\0')
			ffi_set_error(ctx, "Unknown type: '%s'", type_str);
		ring_state_free(ctx->ring_state, buf);
		return NULL;
	}
	if (array_count)
		*array_count = total;
	ring_state_free(ctx->ring_state, buf);
	return type;
}

RING_FUNC(ring_cffi_typeof)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_typeof(name) requires a type name string");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *name = RING_API_GETSTRING(1);

	FFI_StructType *st = (FFI_StructType *)ring_hashtable_findpointer(ctx->structs, (char *)name);
	if (st) {
		FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
		if (!type) {
			RING_API_ERROR("ffi_typeof: out of memory");
			return;
		}
		memset(type, 0, sizeof(FFI_Type));
		type->kind = FFI_KIND_STRUCT;
		type->info.struct_type = st;
		type->ffi_type_ptr = &st->ffi_type_def;
		type->size = st->size;
		type->alignment = st->alignment;
		RING_API_RETMANAGEDCPOINTER(type, "FFI_Type", ffi_gc_free_type);
		return;
	}

	FFI_UnionType *ut = (FFI_UnionType *)ring_hashtable_findpointer(ctx->unions, (char *)name);
	if (ut) {
		FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
		if (!type) {
			RING_API_ERROR("ffi_typeof: out of memory");
			return;
		}
		memset(type, 0, sizeof(FFI_Type));
		type->kind = FFI_KIND_UNION;
		type->info.union_type = ut;
		type->ffi_type_ptr = ut->ffi_elements ? &ut->ffi_type_def : &ffi_type_void;
		type->size = ut->size;
		type->alignment = ut->alignment;
		RING_API_RETMANAGEDCPOINTER(type, "FFI_Type", ffi_gc_free_type);
		return;
	}

	FFI_EnumType *et = (FFI_EnumType *)ring_hashtable_findpointer(ctx->enums, (char *)name);
	if (et) {
		FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
		if (!type) {
			RING_API_ERROR("ffi_typeof: out of memory");
			return;
		}
		memset(type, 0, sizeof(FFI_Type));
		type->kind = FFI_KIND_ENUM;
		type->info.enum_type = et;
		type->ffi_type_ptr = &ffi_type_sint;
		type->size = sizeof(int);
		type->alignment = sizeof(int);
		RING_API_RETMANAGEDCPOINTER(type, "FFI_Type", ffi_gc_free_type);
		return;
	}

	if (ctx->typedefs) {
		FFI_Type *td = (FFI_Type *)ring_hashtable_findpointer(ctx->typedefs, (char *)name);
		if (td) {
			FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
			if (!type) {
				RING_API_ERROR("ffi_typeof: out of memory");
				return;
			}
			*type = *td;
			RING_API_RETMANAGEDCPOINTER(type, "FFI_Type", ffi_gc_free_type);
			return;
		}
	}

	RING_API_ERROR("ffi_typeof: type not found");
}
