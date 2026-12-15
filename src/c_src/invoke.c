/*
 * RingCFFI - Call engine: argument marshalling, ffi_call, and variadic support
 * Author: Youssef Saeed <youssefelkholey@gmail.com>
 * Copyright (c) 2026
 */

#include "ring_cffi_internal.h"

void ffi_temp_init(FFI_TempAllocs *t)
{
	memset(t, 0, sizeof(*t));
}

bool ffi_temp_push(FFI_Context *ctx, FFI_TempAllocs *t, void *ptr, size_t size)
{
	if (!ptr)
		return false;
	size_t stack_max = sizeof(t->stack) / sizeof(t->stack[0]);
	if (t->count < stack_max) {
		t->stack[t->count] = ptr;
		t->stack_sizes[t->count] = size;
		t->count++;
		return true;
	}
	size_t heap_count = t->count - stack_max;
	if (heap_count >= t->cap) {
		size_t new_cap = t->cap == 0 ? 16 : t->cap * 2;
		void **new_arr = (void **)ring_state_malloc(ctx->ring_state, sizeof(void *) * new_cap);
		size_t *new_sizes =
			(size_t *)ring_state_malloc(ctx->ring_state, sizeof(size_t) * new_cap);
		if (!new_arr || !new_sizes) {
			if (new_arr)
				ring_state_free(ctx->ring_state, new_arr);
			if (new_sizes)
				ring_state_free(ctx->ring_state, new_sizes);
			return false;
		}
		if (t->heap && heap_count > 0)
			memcpy(new_arr, t->heap, sizeof(void *) * heap_count);
		if (t->heap_sizes && heap_count > 0)
			memcpy(new_sizes, t->heap_sizes, sizeof(size_t) * heap_count);
		if (t->heap)
			ring_state_free(ctx->ring_state, t->heap);
		if (t->heap_sizes)
			ring_state_free(ctx->ring_state, t->heap_sizes);
		t->heap = new_arr;
		t->heap_sizes = new_sizes;
		t->cap = new_cap;
	}
	t->heap[heap_count] = ptr;
	t->heap_sizes[heap_count] = size;
	t->count++;
	return true;
}

void ffi_temp_free_all(FFI_Context *ctx, FFI_TempAllocs *t)
{
	size_t stack_max = sizeof(t->stack) / sizeof(t->stack[0]);
	size_t stack_n = t->count < stack_max ? t->count : stack_max;
	for (size_t i = 0; i < stack_n; i++)
		ring_state_free(ctx->ring_state, t->stack[i]);
	if (t->heap) {
		size_t heap_n = t->count > stack_max ? (t->count - stack_max) : 0;
		for (size_t i = 0; i < heap_n; i++)
			ring_state_free(ctx->ring_state, t->heap[i]);
		ring_state_free(ctx->ring_state, t->heap);
	}
	if (t->heap_sizes)
		ring_state_free(ctx->ring_state, t->heap_sizes);
	t->heap = NULL;
	t->heap_sizes = NULL;
	t->count = 0;
	t->cap = 0;
}

static bool ffi_temp_range_contains(const void *ptr, size_t size, const void *ret_ptr)
{
	if (!ptr || !ret_ptr || size == 0)
		return false;
	uintptr_t base = (uintptr_t)ptr;
	uintptr_t target = (uintptr_t)ret_ptr;
	return target >= base && (target - base) < size;
}

void ffi_temp_pin_all(FFI_Context *ctx, FFI_TempAllocs *t)
{
	/* A pointer return may alias an argument buffer (strchr, strstr, ...).
	   Keep the temp strings alive until the VM/context is torn down. */
	size_t stack_max = sizeof(t->stack) / sizeof(t->stack[0]);
	size_t stack_n = t->count < stack_max ? t->count : stack_max;
	for (size_t i = 0; i < stack_n; i++) {
		if (t->stack[i])
			ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, t->stack[i],
											  ffi_gc_free_ptr);
	}
	if (t->heap) {
		size_t heap_n = t->count > stack_max ? (t->count - stack_max) : 0;
		for (size_t i = 0; i < heap_n; i++) {
			if (t->heap[i])
				ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, t->heap[i],
												  ffi_gc_free_ptr);
		}
		ring_state_free(ctx->ring_state, t->heap);
	}
	if (t->heap_sizes)
		ring_state_free(ctx->ring_state, t->heap_sizes);
	t->heap = NULL;
	t->heap_sizes = NULL;
	t->count = 0;
	t->cap = 0;
}

void ffi_temp_free_or_pin(FFI_Context *ctx, FFI_TempAllocs *t, const void *ret_ptr)
{
	/* Free every temp string except the one the return pointer points into. */
	size_t stack_max = sizeof(t->stack) / sizeof(t->stack[0]);
	size_t stack_n = t->count < stack_max ? t->count : stack_max;
	for (size_t i = 0; i < stack_n; i++) {
		if (ffi_temp_range_contains(t->stack[i], t->stack_sizes[i], ret_ptr))
			ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, t->stack[i],
											  ffi_gc_free_ptr);
		else
			ring_state_free(ctx->ring_state, t->stack[i]);
	}
	if (t->heap) {
		size_t heap_n = t->count > stack_max ? (t->count - stack_max) : 0;
		for (size_t i = 0; i < heap_n; i++) {
			if (ffi_temp_range_contains(t->heap[i], t->heap_sizes[i], ret_ptr))
				ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, t->heap[i],
												  ffi_gc_free_ptr);
			else
				ring_state_free(ctx->ring_state, t->heap[i]);
		}
		ring_state_free(ctx->ring_state, t->heap);
	}
	if (t->heap_sizes)
		ring_state_free(ctx->ring_state, t->heap_sizes);
	t->heap = NULL;
	t->heap_sizes = NULL;
	t->count = 0;
	t->cap = 0;
}

static char *ffi_unescape_temp(FFI_Context *ctx, const char *str, FFI_TempAllocs *temps)
{
	char *unescaped = ffi_cstring_unescape(ctx->ring_state, str);
	if (!unescaped)
		return NULL;
	if (!ffi_temp_push(ctx, temps, unescaped, strlen(str) + 1)) {
		ring_state_free(ctx->ring_state, unescaped);
		return NULL;
	}
	return unescaped;
}

int ffi_store_arg(FFI_Context *ctx, VM *pVM, List *aArgs, int i, int param_idx, FFI_Type *ptype,
				  char *storage_ptr, ffi_type **out_ffi_type, size_t *out_size,
				  FFI_TempAllocs *temps, bool force_double)
{
	int is_num =
		aArgs ? ring_list_isdouble(aArgs, i + 1) : ring_vm_api_isnumber((void *)pVM, param_idx);
	int is_str =
		aArgs ? ring_list_isstring(aArgs, i + 1) : ring_vm_api_isstring((void *)pVM, param_idx);
	int is_ptr = 0;
	if (aArgs) {
		if (ring_list_islist(aArgs, i + 1)) {
			List *argList = ring_list_getlist(aArgs, i + 1);
			is_ptr = ring_list_iscpointerlist_gc(ctx->ring_state, argList);
		}
	} else {
		is_ptr = ring_vm_api_iscpointer((void *)pVM, param_idx);
	}

	if (ptype && FFI_IS_POINTER_TYPE(ptype)) {
		void *ptr_val = NULL;
		const char *ptr_type = NULL;
		if (aArgs) {
			if (is_ptr) {
				List *argList = ring_list_getlist(aArgs, i + 1);
				ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
				ptr_type = ring_list_getstring(argList, RING_CPOINTER_TYPE);
			} else if (is_str) {
				const char *raw = ring_list_getstring(aArgs, i + 1);
				char *unescaped = ffi_unescape_temp(ctx, raw, temps);
				ptr_val = unescaped ? unescaped : (void *)raw;
			} else if (is_num && ring_list_getdouble(aArgs, i + 1) == 0) {
				ptr_val = NULL;
			} else {
				ring_vm_error(pVM, "expected pointer argument");
				return -1;
			}
		} else {
			if (is_ptr) {
				List *argList = ring_vm_api_getlist((void *)pVM, param_idx);
				ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
				ptr_type = ring_list_getstring(argList, RING_CPOINTER_TYPE);
			} else if (is_str) {
				const char *raw = ring_vm_api_getstring((void *)pVM, param_idx);
				char *unescaped = ffi_unescape_temp(ctx, raw, temps);
				ptr_val = unescaped ? unescaped : (void *)raw;
			} else if (is_num && ring_vm_api_getnumber((void *)pVM, param_idx) == 0) {
				ptr_val = NULL;
			} else {
				ring_vm_error(pVM, "expected pointer argument");
				return -1;
			}
		}

		if (ptr_type && strcmp(ptr_type, "FFI_Callback") == 0 && ptr_val)
			ptr_val = ((FFI_Callback *)ptr_val)->code_ptr;

		*(void **)storage_ptr = ptr_val;
		*out_size = sizeof(void *);
		return 0;
	}

	if (ptype && (ptype->kind == FFI_KIND_STRUCT || ptype->kind == FFI_KIND_UNION)) {
		/* By-value struct/union argument: the Ring side passes an FFI pointer
		   to a buffer of the type's size (e.g. from cffi_new or a previous
		   by-value return); we copy the bytes so the ABI receives a value,
		   not a pointer. */
		void *ptr_val = NULL;
		if (aArgs) {
			if (is_ptr) {
				List *argList = ring_list_getlist(aArgs, i + 1);
				ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
			}
		} else {
			if (is_ptr) {
				List *argList = ring_vm_api_getlist((void *)pVM, param_idx);
				ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
			}
		}
		if (!ptr_val) {
			ring_vm_error(pVM, "struct-by-value argument requires an FFI pointer to the struct");
			return -1;
		}
		memcpy(storage_ptr, ptr_val, ptype->size > 0 ? ptype->size : 1);
		*out_size = ptype->size > 0 ? ptype->size : sizeof(int);
		return 0;
	}

	if (ptype && (ptype->kind == FFI_KIND_COMPLEX_FLOAT || ptype->kind == FFI_KIND_COMPLEX_DOUBLE ||
				  ptype->kind == FFI_KIND_COMPLEX_LONGDOUBLE)) {
		/* By-value _Complex argument: an FFI blob pointer (raw bytes) or a
		   [re, im] number list. Item-type checks matter: a plain list's
		   first slot holds a double, not a cpointer, and reading it as a
		   pointer yields garbage. */
		void *ptr_val = NULL;
		bool have_list = false;
		double re = 0.0, im = 0.0;

		if (aArgs) {
			if (ring_list_islist(aArgs, i + 1)) {
				List *argList = ring_list_getlist(aArgs, i + 1);
				if (is_ptr) {
					ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
				} else if (ring_list_getsize(argList) >= 2 && ring_list_isdouble(argList, 1) &&
						   ring_list_isdouble(argList, 2)) {
					have_list = true;
					re = ring_list_getdouble(argList, 1);
					im = ring_list_getdouble(argList, 2);
				}
			}
		} else {
			if (is_ptr) {
				List *argList = ring_vm_api_getlist((void *)pVM, param_idx);
				ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
			} else if (ring_vm_api_islist((void *)pVM, param_idx)) {
				List *argList = ring_vm_api_getlist((void *)pVM, param_idx);
				if (ring_list_getsize(argList) >= 2 && ring_list_isdouble(argList, 1) &&
					ring_list_isdouble(argList, 2)) {
					have_list = true;
					re = ring_list_getdouble(argList, 1);
					im = ring_list_getdouble(argList, 2);
				}
			}
		}

		if (have_list) {
			if (ffi_complex_pack(storage_ptr, ptype, re, im)) {
				*out_size = ptype->size > 0 ? ptype->size : sizeof(double) * 2;
				return 0;
			}
		}
		if (ptr_val) {
			memcpy(storage_ptr, ptr_val, ptype->size > 0 ? ptype->size : 1);
			*out_size = ptype->size > 0 ? ptype->size : sizeof(int);
			return 0;
		}
		ring_vm_error(pVM, "complex argument requires a [re, im] list or an FFI pointer");
		return -1;
	}

	if (is_num) {
		double val = aArgs ? ring_list_getdouble(aArgs, i + 1)
						   : ring_vm_api_getnumber((void *)pVM, param_idx);
		if (ptype) {
			ffi_write_typed_value(storage_ptr, ptype, val);
			*out_size = ptype->size > 0 ? ptype->size : sizeof(int);
		} else {
			if (!force_double && val == (double)(int)val && val >= -2147483648.0 &&
				val <= 2147483647.0) {
				*out_ffi_type = FFI_VARIADIC_INT_TYPE;
				*(ffi_sarg *)storage_ptr = (ffi_sarg)(int)val;
				*out_size = FFI_VARIADIC_INT_SIZE;
			} else {
				*out_ffi_type = &ffi_type_double;
				*(double *)storage_ptr = val;
				*out_size = sizeof(double);
			}
		}
		return 0;
	}

	if (is_str) {
		const char *str = aArgs ? ring_list_getstring(aArgs, i + 1)
								: ring_vm_api_getstring((void *)pVM, param_idx);
		if (ptype && ffi_is_int128(ptype->kind)) {
			if (!ffi_parse_i128(str, storage_ptr, ptype->kind == FFI_KIND_UINT128)) {
				ring_vm_error(pVM, "invalid int128 string value");
				return -1;
			}
			*out_size = 16;
			return 0;
		} else if (ptype && ptype->kind == FFI_KIND_LONGDOUBLE) {
			/* A string arg for a long double parameter keeps full 80-bit
			   precision (numbers go through double) */
			if (!ffi_parse_ld(str, (long double *)storage_ptr)) {
				ring_vm_error(pVM, "invalid long double string value");
				return -1;
			}
			*out_size = sizeof(long double);
			return 0;
		} else if (ptype && ffi_is_64bit_int(ptype->kind)) {
			if (!ffi_parse_i64(str, storage_ptr, ffi_is_unsigned_64bit_int(ptype->kind))) {
				ring_vm_error(pVM, "invalid or out-of-range 64-bit integer string value");
				return -1;
			}
			*out_size = ptype->size;
		} else if (ptype && FFI_IS_POINTER_TYPE(ptype)) {
			char *unescaped = ffi_unescape_temp(ctx, str, temps);
			*(const char **)storage_ptr = unescaped ? unescaped : str;
			*out_size = sizeof(void *);
		} else if (!ptype) {
			*out_ffi_type = &ffi_type_pointer;
			char *unescaped = ffi_unescape_temp(ctx, str, temps);
			*(const char **)storage_ptr = unescaped ? unescaped : str;
			*out_size = sizeof(void *);
		} else {
			ring_vm_error(pVM, "type mismatch, string passed to non-pointer/non-64bit parameter");
			return -1;
		}
		return 0;
	}

	if (is_ptr) {
		void *ptr_val = NULL;
		const char *ptr_type = NULL;
		if (aArgs) {
			List *argList = ring_list_getlist(aArgs, i + 1);
			ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
			ptr_type = ring_list_getstring(argList, RING_CPOINTER_TYPE);
		} else {
			List *argList = ring_vm_api_getlist((void *)pVM, param_idx);
			ptr_val = ring_list_getpointer(argList, RING_CPOINTER_POINTER);
			ptr_type = ring_list_getstring(argList, RING_CPOINTER_TYPE);
		}

		if (ptr_type && strcmp(ptr_type, "FFI_Callback") == 0 && ptr_val)
			ptr_val = ((FFI_Callback *)ptr_val)->code_ptr;

		if (!ptype)
			*out_ffi_type = &ffi_type_pointer;
		*(void **)storage_ptr = ptr_val;
		*out_size = sizeof(void *);
		return 0;
	}

	if (!ptype) {
		*out_ffi_type = FFI_VARIADIC_INT_TYPE;
		*(ffi_sarg *)storage_ptr = 0;
		*out_size = FFI_VARIADIC_INT_SIZE;
		return 0;
	}

	ring_vm_error(pVM, "unsupported argument type");
	return -1;
}

#if defined(_MSC_VER)
#define FFI_ALIGN16 __declspec(align(16))
#elif defined(__GNUC__) || defined(__clang__)
#define FFI_ALIGN16 __attribute__((aligned(16)))
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define FFI_ALIGN16 _Alignas(16)
#else
#define FFI_ALIGN16
#endif

int ffi_call_function(FFI_Context *ctx, VM *pVM, FFI_Function *func, List *aArgs, int api_offset)
{
	if (!func || !func->type || !func->type->return_type) {
		ring_vm_error(pVM, "invalid function definition");
		return -1;
	}

	int fixed_count = func->type->param_count;

	int arg_count;
	if (aArgs)
		arg_count = ring_list_getsize(aArgs);
	else
		arg_count = ring_vm_api_paracount((void *)pVM) - api_offset + 1;

	if (arg_count != fixed_count) {
		char err[256];
		snprintf(err, sizeof(err), "expected %d arguments, got %d", fixed_count, arg_count);
		ring_vm_error(pVM, err);
		return -1;
	}

	FFI_TempAllocs temps;
	ffi_temp_init(&temps);

	FFI_ALIGN16 unsigned char stack_storage[256];
	void *stack_values[16];
	void **arg_values = NULL;
	void *arg_storage = NULL;
	bool heap_storage = false;
	bool heap_values = false;

	if (arg_count > 0) {
		size_t storage_size = 0;
		for (int i = 0; i < arg_count; i++) {
			FFI_Type *ptype = func->type->param_types[i];
			size_t align = ptype->alignment > 0 ? ptype->alignment : 1;
			storage_size = FFI_ALIGN(storage_size, align);
			if (FFI_IS_POINTER_TYPE(ptype)) {
				storage_size += sizeof(void *);
				storage_size = FFI_ALIGN(storage_size, 16);
			} else {
				storage_size += ptype->size > 0 ? ptype->size : sizeof(int);
			}
		}
		storage_size = FFI_ALIGN(storage_size, 16);

		if (storage_size <= sizeof(stack_storage)) {
			memset(stack_storage, 0, storage_size);
			arg_storage = stack_storage;
		} else {
			arg_storage = ring_state_calloc(ctx->ring_state, 1, storage_size);
			heap_storage = true;
		}

		if (arg_count <= 16) {
			arg_values = stack_values;
		} else {
			arg_values = (void **)ring_state_malloc(ctx->ring_state, sizeof(void *) * arg_count);
			heap_values = true;
		}

		if (!arg_storage || !arg_values) {
			ring_vm_error(pVM, "out of memory");
			goto cleanup;
		}

		size_t current_offset = 0;

		for (int i = 0; i < arg_count; i++) {
			FFI_Type *ptype = func->type->param_types[i];
			current_offset = FFI_ALIGN(current_offset, ptype->alignment > 0 ? ptype->alignment : 1);
			arg_values[i] = (char *)arg_storage + current_offset;
			char *storage_ptr = (char *)arg_values[i];

			int param_idx = aArgs ? 0 : (api_offset + i);

			ffi_type *unused_ffi_type = NULL;
			size_t wrote = 0;
			if (ffi_store_arg(ctx, pVM, aArgs, i, param_idx, ptype, storage_ptr, &unused_ffi_type,
							  &wrote, &temps, false) < 0)
				goto cleanup;

			current_offset += wrote;
			if (FFI_IS_POINTER_TYPE(ptype))
				current_offset = FFI_ALIGN(current_offset, 16);
		}
	}

	{
		FFI_Type *ret_type = func->type->return_type;
		const void *ret_ptr = NULL;
		if (ret_type && (ffi_kind_is_aggregate(ret_type->kind) || ffi_is_int128(ret_type->kind))) {
			/* By-value struct/union/complex/int128 return: libffi requires at
			   least sizeof(ffi_arg) bytes even for small aggregates. */
			size_t ret_size = ret_type->size > 0 ? ret_type->size : 1;
			size_t alloc_size = ret_size >= sizeof(ffi_arg) ? ret_size : sizeof(ffi_arg);
			void *ret_buf = ring_state_calloc(ctx->ring_state, 1, alloc_size);
			if (!ret_buf) {
				ring_vm_error(pVM, "out of memory");
				goto cleanup;
			}
			if (!func->plan)
				func->plan = ffi_call_plan_alloc(&func->cif);
			if (func->plan)
				ffi_call_plan_invoke(func->plan, FFI_FN(func->func_ptr), ret_buf, arg_values);
			else
				ffi_call(&func->cif, FFI_FN(func->func_ptr), ret_buf, arg_values);
			if (ffi_is_int128(ret_type->kind))
				ffi_push_i128_return(ctx, pVM, ret_buf, ret_type);
			else if (ret_type->kind == FFI_KIND_COMPLEX_FLOAT ||
					 ret_type->kind == FFI_KIND_COMPLEX_DOUBLE ||
					 ret_type->kind == FFI_KIND_COMPLEX_LONGDOUBLE)
				ffi_push_complex_return(ctx, pVM, ret_buf, ret_type);
			else
				ffi_push_struct_return(ctx, pVM, ret_buf, ret_type);
			ring_state_free(ctx->ring_state, ret_buf);
		} else {
			union {
				ffi_arg u;
				int8_t i8;
				uint8_t u8;
				int16_t i16;
				uint16_t u16;
				int32_t i32;
				uint32_t u32;
				int64_t i64;
				uint64_t u64;
				float f;
				double d;
				long double ld;
				void *p;
			} result;

			memset(&result, 0, sizeof(result));
			if (!func->plan)
				func->plan = ffi_call_plan_alloc(&func->cif);
			if (func->plan)
				ffi_call_plan_invoke(func->plan, FFI_FN(func->func_ptr), &result, arg_values);
			else
				ffi_call(&func->cif, FFI_FN(func->func_ptr), &result, arg_values);
			ffi_push_return_value(pVM, &result, ret_type);
			if (ret_type->kind == FFI_KIND_POINTER ||
				(ret_type->kind == FFI_KIND_STRING && ret_type->pointer_depth > 0))
				ret_ptr = result.p;
		}

		if (ffi_type_contains_pointer(ret_type)) {
			if (ret_type->kind == FFI_KIND_POINTER ||
				(ret_type->kind == FFI_KIND_STRING && ret_type->pointer_depth > 0))
				ffi_temp_free_or_pin(ctx, &temps, ret_ptr);
			else
				ffi_temp_pin_all(ctx, &temps);
		} else {
			ffi_temp_free_all(ctx, &temps);
		}
		if (heap_storage && arg_storage)
			ring_state_free(ctx->ring_state, arg_storage);
		if (heap_values && arg_values)
			ring_state_free(ctx->ring_state, arg_values);
		return 0;
	}

cleanup:
	ffi_temp_free_all(ctx, &temps);
	if (heap_storage && arg_storage)
		ring_state_free(ctx->ring_state, arg_storage);
	if (heap_values && arg_values)
		ring_state_free(ctx->ring_state, arg_values);
	return -1;
}

static void ffi_variadic_double_hints(const char *fmt, bool *hints, int count)
{
	if (!fmt || !hints || count <= 0)
		return;

	const char *p = fmt;
	int idx = 0;
	while (*p && idx < count) {
		if (*p++ != '%')
			continue;
		if (*p == '%') {
			p++;
			continue;
		}

		/* flags */
		while (*p == '-' || *p == '+' || *p == ' ' || *p == '#' || *p == '0' || *p == '\'')
			p++;
		/* field width (a '*' consumes an int argument) */
		if (*p == '*') {
			idx++;
			p++;
		} else {
			while (isdigit((unsigned char)*p))
				p++;
		}
		/* precision */
		if (*p == '.') {
			p++;
			if (*p == '*') {
				idx++;
				p++;
			} else {
				while (isdigit((unsigned char)*p))
					p++;
			}
		}
		/* length modifiers */
		while (*p == 'h' || *p == 'l' || *p == 'j' || *p == 'z' || *p == 't' || *p == 'L' ||
			   *p == 'q')
			p++;
		if (!*p)
			break;

		char conv = *p++;
		if (conv == 'm') /* glibc %m consumes no argument */
			continue;
		if (idx < count) {
			switch (conv) {
			case 'f':
			case 'F':
			case 'e':
			case 'E':
			case 'g':
			case 'G':
			case 'a':
			case 'A':
				hints[idx] = true;
				break;
			default:
				break;
			}
		}
		idx++;
	}
}

int ffi_call_variadic(FFI_Context *ctx, VM *pVM, FFI_Function *func, List *aArgs, int api_offset)
{
	if (!func || !func->type || !func->type->return_type) {
		ring_vm_error(pVM, "invalid variadic function definition");
		return -1;
	}

	int fixed_count = func->type->param_count;

	int arg_count;
	if (aArgs)
		arg_count = ring_list_getsize(aArgs);
	else
		arg_count = ring_vm_api_paracount((void *)pVM) - api_offset + 1;

	if (arg_count < fixed_count) {
		ring_vm_error(pVM, "not enough arguments for variadic call");
		return -1;
	}

	FFI_TempAllocs temps;
	ffi_temp_init(&temps);

	int variadic_count = arg_count - fixed_count;
	bool *var_double = NULL;
	if (variadic_count > 0) {
		var_double = (bool *)ring_state_calloc(ctx->ring_state, (size_t)variadic_count, sizeof(bool));

		/* A printf-style format string lets us keep whole-number doubles as
		   doubles for %f/%e/%g instead of promoting them to int. */
		const char *fmt = NULL;
		for (int fi = fixed_count - 1; fi >= 0; fi--) {
			FFI_Type *pt = func->type->param_types ? func->type->param_types[fi] : NULL;
			if (!pt || !FFI_IS_POINTER_TYPE(pt))
				continue;
			if (aArgs) {
				if (ring_list_isstring(aArgs, fi + 1)) {
					fmt = ring_list_getstring(aArgs, fi + 1);
					break;
				}
			} else if (ring_vm_api_isstring((void *)pVM, api_offset + fi)) {
				fmt = ring_vm_api_getstring((void *)pVM, api_offset + fi);
				break;
			}
		}
		if (var_double && fmt)
			ffi_variadic_double_hints(fmt, var_double, variadic_count);
	}

	ffi_type **arg_types = NULL;
	void **arg_values = NULL;
	void *arg_storage = NULL;

	if (arg_count > 0) {
		arg_types = (ffi_type **)ring_state_malloc(ctx->ring_state, sizeof(ffi_type *) * arg_count);
		arg_values = (void **)ring_state_malloc(ctx->ring_state, sizeof(void *) * arg_count);

		size_t storage_size = 0;
		for (int i = 0; i < arg_count; i++) {
			if (i < fixed_count && func->type->param_types) {
				FFI_Type *ptype = func->type->param_types[i];
				storage_size = FFI_ALIGN(storage_size, ptype->alignment > 0 ? ptype->alignment : 1);
				if (FFI_IS_POINTER_TYPE(ptype)) {
					storage_size += sizeof(void *);
					storage_size = FFI_ALIGN(storage_size, 16);
				} else {
					storage_size += ptype->size > 0 ? ptype->size : sizeof(int);
				}
			} else {
				storage_size = FFI_ALIGN(storage_size, 16);
				storage_size += sizeof(double) + sizeof(void *);
				storage_size = FFI_ALIGN(storage_size, 16);
			}
		}
		storage_size = FFI_ALIGN(storage_size, 16);

		arg_storage = ring_state_calloc(ctx->ring_state, 1, storage_size);

		if (!arg_types || !arg_values || !arg_storage) {
			ffi_temp_free_all(ctx, &temps);
			if (var_double)
				ring_state_free(ctx->ring_state, var_double);
			if (arg_types)
				ring_state_free(ctx->ring_state, arg_types);
			if (arg_values)
				ring_state_free(ctx->ring_state, arg_values);
			if (arg_storage)
				ring_state_free(ctx->ring_state, arg_storage);
			ring_vm_error(pVM, "out of memory");
			return -1;
		}
		memset(arg_types, 0, sizeof(ffi_type *) * arg_count);

		size_t current_offset = 0;

		for (int i = 0; i < arg_count; i++) {
			int param_idx = aArgs ? 0 : (api_offset + i);
			FFI_Type *ptype =
				(i < fixed_count && func->type->param_types) ? func->type->param_types[i] : NULL;

			if (ptype) {
				current_offset =
					FFI_ALIGN(current_offset, ptype->alignment > 0 ? ptype->alignment : 1);
				arg_values[i] = (char *)arg_storage + current_offset;
				arg_types[i] = ptype->ffi_type_ptr;
			} else {
				current_offset = FFI_ALIGN(current_offset, 16);
				arg_values[i] = (char *)arg_storage + current_offset;
			}
			char *storage_ptr = (char *)arg_values[i];

			ffi_type *inferred_ffi_type = NULL;
			size_t wrote = 0;
			bool force_double =
				var_double && i >= fixed_count && var_double[i - fixed_count];
			if (ffi_store_arg(ctx, pVM, aArgs, i, param_idx, ptype, storage_ptr, &inferred_ffi_type,
							  &wrote, &temps, force_double) < 0) {
				ffi_temp_free_all(ctx, &temps);
				if (var_double)
					ring_state_free(ctx->ring_state, var_double);
				ring_state_free(ctx->ring_state, arg_types);
				ring_state_free(ctx->ring_state, arg_values);
				ring_state_free(ctx->ring_state, arg_storage);
				return -1;
			}

			if (!ptype && inferred_ffi_type)
				arg_types[i] = inferred_ffi_type;

			current_offset += wrote;
			if ((ptype && FFI_IS_POINTER_TYPE(ptype)) || (!ptype && wrote == sizeof(void *)))
				current_offset = FFI_ALIGN(current_offset, 16);
		}
	}

	ffi_cif var_cif;
	ffi_status status = ffi_prep_cif_var(&var_cif, func->type->abi, fixed_count, arg_count,
										 func->type->return_type->ffi_type_ptr, arg_types);
	if (status != FFI_OK) {
		ffi_temp_free_all(ctx, &temps);
		if (var_double)
			ring_state_free(ctx->ring_state, var_double);
		if (arg_types)
			ring_state_free(ctx->ring_state, arg_types);
		if (arg_values)
			ring_state_free(ctx->ring_state, arg_values);
		if (arg_storage)
			ring_state_free(ctx->ring_state, arg_storage);
		ring_vm_error(pVM, "failed to prepare variadic cif");
		return -1;
	}

	FFI_Type *ret_type = func->type->return_type;
	const void *ret_ptr = NULL;
	if (ret_type && (ffi_kind_is_aggregate(ret_type->kind) || ffi_is_int128(ret_type->kind))) {
		size_t ret_size = ret_type->size > 0 ? ret_type->size : 1;
		size_t alloc_size = ret_size >= sizeof(ffi_arg) ? ret_size : sizeof(ffi_arg);
		void *ret_buf = ring_state_calloc(ctx->ring_state, 1, alloc_size);
		if (!ret_buf) {
			ffi_temp_free_all(ctx, &temps);
			if (var_double)
				ring_state_free(ctx->ring_state, var_double);
			if (arg_types)
				ring_state_free(ctx->ring_state, arg_types);
			if (arg_values)
				ring_state_free(ctx->ring_state, arg_values);
			if (arg_storage)
				ring_state_free(ctx->ring_state, arg_storage);
			ring_vm_error(pVM, "out of memory");
			return -1;
		}
		ffi_call(&var_cif, FFI_FN(func->func_ptr), ret_buf, arg_values);
		if (ffi_is_int128(ret_type->kind))
			ffi_push_i128_return(ctx, pVM, ret_buf, ret_type);
		else if (ret_type->kind == FFI_KIND_COMPLEX_FLOAT ||
				 ret_type->kind == FFI_KIND_COMPLEX_DOUBLE ||
				 ret_type->kind == FFI_KIND_COMPLEX_LONGDOUBLE)
			ffi_push_complex_return(ctx, pVM, ret_buf, ret_type);
		else
			ffi_push_struct_return(ctx, pVM, ret_buf, ret_type);
		ring_state_free(ctx->ring_state, ret_buf);
	} else {
		union {
			ffi_arg u;
			int8_t i8;
			uint8_t u8;
			int16_t i16;
			uint16_t u16;
			int32_t i32;
			uint32_t u32;
			int64_t i64;
			uint64_t u64;
			float f;
			double d;
			long double ld;
			void *p;
		} result;
		memset(&result, 0, sizeof(result));

		ffi_call(&var_cif, FFI_FN(func->func_ptr), &result, arg_values);
		ffi_push_return_value(pVM, &result, ret_type);
		if (ret_type->kind == FFI_KIND_POINTER ||
			(ret_type->kind == FFI_KIND_STRING && ret_type->pointer_depth > 0))
			ret_ptr = result.p;
	}

	if (ffi_type_contains_pointer(ret_type)) {
		if (ret_type->kind == FFI_KIND_POINTER ||
			(ret_type->kind == FFI_KIND_STRING && ret_type->pointer_depth > 0))
			ffi_temp_free_or_pin(ctx, &temps, ret_ptr);
		else
			ffi_temp_pin_all(ctx, &temps);
	} else {
		ffi_temp_free_all(ctx, &temps);
	}
	if (var_double)
		ring_state_free(ctx->ring_state, var_double);
	if (arg_types)
		ring_state_free(ctx->ring_state, arg_types);
	if (arg_values)
		ring_state_free(ctx->ring_state, arg_values);
	if (arg_storage)
		ring_state_free(ctx->ring_state, arg_storage);

	return 0;
}

RING_FUNC(ring_cffi_invoke)
{
	if (RING_API_PARACOUNT < 1) {
		RING_API_ERROR("ffi_invoke(func [, args...]) requires at least 1 parameter");
		return;
	}

	if (!RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_invoke: first parameter must be a function handle");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	FFI_Function *func = (FFI_Function *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!func || (!func->cif_prepared && !(func->type && func->type->is_variadic))) {
		RING_API_ERROR("ffi_invoke: invalid function handle");
		return;
	}

	List *aArgs = NULL;
	if (RING_API_PARACOUNT >= 2 && RING_API_ISLIST(2) && !RING_API_ISCPOINTER(2)) {
		aArgs = RING_API_GETLIST(2);
	}

	if (func->type && func->type->is_variadic)
		ffi_call_variadic(ctx, (VM *)pPointer, func, aArgs, 2);
	else
		ffi_call_function(ctx, (VM *)pPointer, func, aArgs, 2);
}

RING_FUNC(ring_cffi_varfunc)
{
	if (RING_API_PARACOUNT < 3) {
		RING_API_ERROR("ffi_varfunc(lib, name, rettype [, argtypes_list]) "
					   "requires at least 3 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_varfunc: first parameter must be a library handle");
		return;
	}
	if (!RING_API_ISSTRING(2) || !RING_API_ISSTRING(3)) {
		RING_API_ERROR("ffi_varfunc: name and return type must be strings");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	FFI_Library *lib = (FFI_Library *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!lib) {
		RING_API_ERROR("ffi_varfunc: invalid library handle");
		return;
	}

	const char *func_name = RING_API_GETSTRING(2);
	const char *ret_type_str = RING_API_GETSTRING(3);

	void *func_ptr = ffi_library_symbol(lib, func_name);
	if (!func_ptr) {
		ffi_set_error(ctx, "Symbol '%s' not found in library", func_name);
		RING_API_ERROR(ffi_get_error(ctx));
		return;
	}

	FFI_Type *ret_type = ffi_type_parse(ctx, ret_type_str);
	if (!ret_type) {
		RING_API_ERROR("ffi_varfunc: unknown return type");
		return;
	}

	int param_count = 0;
	FFI_Type **param_types = NULL;

	if (RING_API_PARACOUNT >= 4 && RING_API_ISLIST(4)) {
		List *argTypes = RING_API_GETLIST(4);
		param_types = parse_type_list(ctx, argTypes, &param_count);
		if (!param_types && param_count < 0) {
			RING_API_ERROR("ffi_varfunc: parameter types must be valid strings");
			return;
		}
	}

	ffi_abi abi = FFI_DEFAULT_ABI;
	if (RING_API_PARACOUNT >= 5 && RING_API_ISSTRING(5)) {
		if (!ffi_abi_parse(RING_API_GETSTRING(5), &abi)) {
			ffi_set_error(ctx, "ffi_varfunc: ABI '%s' is not valid on this platform",
						  RING_API_GETSTRING(5));
			RING_API_ERROR(ffi_get_error(ctx));
			if (param_types)
				ring_state_free(ctx->ring_state, param_types);
			return;
		}
	}

	FFI_Function *func = (FFI_Function *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Function));
	if (!func) {
		if (param_types)
			ring_state_free(ctx->ring_state, param_types);
		RING_API_ERROR("ffi_varfunc: out of memory");
		return;
	}
	memset(func, 0, sizeof(FFI_Function));

	func->func_ptr = func_ptr;

	FFI_FuncType *ftype = (FFI_FuncType *)ring_state_malloc(ctx->ring_state, sizeof(FFI_FuncType));
	if (!ftype) {
		ring_state_free(ctx->ring_state, func);
		if (param_types)
			ring_state_free(ctx->ring_state, param_types);
		RING_API_ERROR("ffi_varfunc: out of memory");
		return;
	}
	memset(ftype, 0, sizeof(FFI_FuncType));
	ftype->return_type = ret_type;
	ftype->param_types = param_types;
	ftype->param_count = param_count;
	ftype->is_variadic = true;
	ftype->abi = abi;
	func->type = ftype;
	func->cif_prepared = false;

	RING_API_RETMANAGEDCPOINTER(func, "FFI_VarFunction", ffi_gc_free_func);
}

RING_FUNC(ring_cffi_varcall)
{
	if (RING_API_PARACOUNT < 1) {
		RING_API_ERROR("ffi_varcall(func, [args...]) requires at least 1 parameter");
		return;
	}

	if (!RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_varcall: first parameter must be a variadic function handle");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	FFI_Function *func = (FFI_Function *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!func || !func->type || !func->type->is_variadic) {
		RING_API_ERROR("ffi_varcall: invalid variadic function handle");
		return;
	}

	List *aArgs = NULL;
	if (RING_API_PARACOUNT >= 2 && RING_API_ISLIST(2) && !RING_API_ISCPOINTER(2)) {
		aArgs = RING_API_GETLIST(2);
	}

	ffi_call_variadic(ctx, (VM *)pPointer, func, aArgs, 2);
}
