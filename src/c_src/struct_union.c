/*
 * RingCFFI - Struct, union, and enum definitions with field access
 * Author: Youssef Saeed <youssefelkholey@gmail.com>
 * Copyright (c) 2026
 */

#include "ring_cffi_internal.h"

FFI_StructType *ffi_struct_define(FFI_Context *ctx, const char *name)
{
	FFI_StructType *st =
		(FFI_StructType *)ring_state_malloc(ctx->ring_state, sizeof(FFI_StructType));
	if (!st)
		return NULL;

	memset(st, 0, sizeof(FFI_StructType));
	if (name) {
		st->name = (char *)ring_state_malloc(ctx->ring_state, strlen(name) + 1);
		if (!st->name) {
			ring_state_free(ctx->ring_state, st);
			return NULL;
		}
		strcpy(st->name, name);
	}

	ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, st, ffi_gc_free_struct_type);

	return st;
}

int ffi_struct_add_field_full(FFI_Context *ctx, FFI_StructType *st, const char *name,
							  FFI_Type *type, size_t bit_width, bool is_bitfield,
							  size_t array_count)
{
	if (!st || !name || !type)
		return -1;

	FFI_StructField *field =
		(FFI_StructField *)ring_state_malloc(ctx->ring_state, sizeof(FFI_StructField));
	if (!field)
		return -1;

	memset(field, 0, sizeof(FFI_StructField));
	field->name = ring_state_malloc(ctx->ring_state, strlen(name) + 1);
	if (!field->name) {
		ring_state_free(ctx->ring_state, field);
		return -1;
	}
	strcpy(field->name, name);
	field->type = type;
	field->bit_width = bit_width;
	field->is_bitfield = is_bitfield;
	field->array_count = array_count;

	if (!st->fields) {
		st->fields = field;
	} else {
		FFI_StructField *last = st->fields;
		while (last->next)
			last = last->next;
		last->next = field;
	}
	st->field_count++;

	return 0;
}

int ffi_struct_add_field(FFI_Context *ctx, FFI_StructType *st, const char *name, FFI_Type *type,
						 size_t bit_width)
{
	return ffi_struct_add_field_full(ctx, st, name, type, bit_width, bit_width > 0, 0);
}

static bool ffi_elems_push(FFI_Context *ctx, ffi_type ***elems, size_t *count, size_t *cap,
						   ffi_type *item)
{
	if (*count + 1 >= *cap) {
		size_t new_cap = (*cap == 0) ? 16 : (*cap * 2);
		ffi_type **new_arr =
			(ffi_type **)ring_state_malloc(ctx->ring_state, sizeof(ffi_type *) * new_cap);
		if (!new_arr)
			return false;
		if (*elems && *count > 0)
			memcpy(new_arr, *elems, sizeof(ffi_type *) * (*count));
		if (*elems)
			ring_state_free(ctx->ring_state, *elems);
		*elems = new_arr;
		*cap = new_cap;
	}
	(*elems)[(*count)++] = item;
	return true;
}

int ffi_struct_finalize(FFI_Context *ctx, FFI_StructType *st)
{
	if (!st)
		return -1;

	int count = st->field_count;
	if (count == 0) {
		st->size = 0;
		st->alignment = 1;
		st->ffi_type_def.size = 0;
		st->ffi_type_def.alignment = 0;
		st->ffi_type_def.type = FFI_TYPE_STRUCT;
		st->ffi_type_def.elements = NULL;
		if (st->name)
			ffi_ht_set_ptr(ctx, ctx->structs, st->name, st);
		return 0;
	}

	if (st->ffi_elements) {
		ring_state_free(ctx->ring_state, st->ffi_elements);
		st->ffi_elements = NULL;
	}

	ffi_type **elems = NULL;
	size_t elem_count = 0;
	size_t elem_cap = 0;

	FFI_StructField *field = st->fields;
	size_t byte_offset = 0;
	size_t bit_pos = 0;
	size_t max_align = 1;
	size_t current_bf_unit_size = 0;

	while (field) {
		if (field->is_bitfield) {
			size_t unit_size = field->type->size;
			size_t field_align = field->type->alignment > 0 ? field->type->alignment : 1;

			if (unit_size == 0) {
				ring_state_free(ctx->ring_state, elems);
				ffi_set_error(ctx, "Invalid zero-sized bitfield type");
				return -1;
			}

			if (field->bit_width == 0) {
				/* Zero-width bitfield forces next bitfield to next alignment boundary. */
				if (bit_pos > 0) {
					byte_offset += current_bf_unit_size;
					bit_pos = 0;
				}
				byte_offset = FFI_ALIGN(byte_offset, field_align);
				field->offset = byte_offset;
				field->size = 0;
				field->bit_offset = 0;
			} else {
				size_t unit_bits = unit_size * 8;
				if (field_align > max_align)
					max_align = field_align;

				if (bit_pos > 0 && (bit_pos + field->bit_width) > unit_bits) {
					byte_offset += current_bf_unit_size;
					bit_pos = 0;
				}

				if (bit_pos == 0) {
					byte_offset = FFI_ALIGN(byte_offset, field_align);
					current_bf_unit_size = unit_size;
					/* Emit one libffi element per packed storage unit. */
					if (!ffi_elems_push(ctx, &elems, &elem_count, &elem_cap,
										field->type->ffi_type_ptr)) {
						ring_state_free(ctx->ring_state, elems);
						return -1;
					}
				}

				field->offset = byte_offset;
				field->size = unit_size;
				field->bit_offset = bit_pos;
				bit_pos += field->bit_width;

				while (bit_pos >= unit_bits) {
					byte_offset += current_bf_unit_size;
					bit_pos -= unit_bits;
				}
			}
		} else {
			if (bit_pos > 0) {
				byte_offset += current_bf_unit_size;
				bit_pos = 0;
			}

			size_t align = field->type->alignment > 0 ? field->type->alignment : 1;
			if (align > max_align)
				max_align = align;

			size_t arr_n = field->array_count > 0 ? field->array_count : 1;
			if (field->type->size > 0 && arr_n > SIZE_MAX / field->type->size) {
				ring_state_free(ctx->ring_state, elems);
				ffi_set_error(ctx, "Struct field array size overflow");
				return -1;
			}

			byte_offset = FFI_ALIGN(byte_offset, align);
			field->offset = byte_offset;
			field->size = field->type->size * arr_n;
			byte_offset += field->size;

			for (size_t k = 0; k < arr_n; k++) {
				if (!ffi_elems_push(ctx, &elems, &elem_count, &elem_cap,
									field->type->ffi_type_ptr)) {
					ring_state_free(ctx->ring_state, elems);
					return -1;
				}
			}
		}
		field = field->next;
	}

	if (!ffi_elems_push(ctx, &elems, &elem_count, &elem_cap, NULL)) {
		ring_state_free(ctx->ring_state, elems);
		return -1;
	}
	st->ffi_elements = elems;

	if (bit_pos > 0) {
		byte_offset += current_bf_unit_size;
		bit_pos = 0;
	}

	st->alignment = max_align;
	st->size = FFI_ALIGN(byte_offset, max_align);

	st->ffi_type_def.size = 0;
	st->ffi_type_def.alignment = 0;
	st->ffi_type_def.type = FFI_TYPE_STRUCT;
	st->ffi_type_def.elements = st->ffi_elements;

	if (st->name) {
		ffi_ht_set_ptr(ctx, ctx->structs, st->name, st);
	}

	return 0;
}

int ffi_union_finalize(FFI_Context *ctx, FFI_UnionType *ut)
{
	if (!ctx || !ut)
		return -1;

	size_t max_size = 0;
	size_t max_align = 1;
	size_t elem_total = 0;
	FFI_StructField *field = ut->fields;
	while (field) {
		if (field->type) {
			size_t arr_n = field->array_count > 0 ? field->array_count : 1;
			if (field->type->size > 0 && arr_n > SIZE_MAX / field->type->size) {
				ffi_set_error(ctx, "Union field array size overflow");
				return -1;
			}
			size_t field_size = field->type->size * arr_n;
			if (field_size > max_size)
				max_size = field_size;
			if (field->type->alignment > max_align)
				max_align = field->type->alignment;
			if (arr_n > SIZE_MAX - elem_total) {
				ffi_set_error(ctx, "Union field element count overflow");
				return -1;
			}
			elem_total += arr_n;
		}
		field = field->next;
	}

	ut->alignment = max_align;
	ut->size = FFI_ALIGN(max_size, max_align);

	if (ut->ffi_elements) {
		ring_state_free(ctx->ring_state, ut->ffi_elements);
		ut->ffi_elements = NULL;
	}

	/* libffi has no FFI_TYPE_UNION: emulate a union as a struct with preset
	   size/alignment (ffi_prep_cif leaves them alone when non-zero). */
	if (ut->field_count > 0 && elem_total <= (SIZE_MAX / sizeof(ffi_type *)) - 1) {
		ut->ffi_elements = (ffi_type **)ring_state_malloc(
			ctx->ring_state, sizeof(ffi_type *) * (elem_total + 1));
		if (ut->ffi_elements) {
			size_t idx = 0;
			field = ut->fields;
			while (field) {
				if (field->type) {
					size_t arr_n = field->array_count > 0 ? field->array_count : 1;
					for (size_t k = 0; k < arr_n; k++)
						ut->ffi_elements[idx++] = field->type->ffi_type_ptr;
				}
				field = field->next;
			}
			ut->ffi_elements[idx] = NULL;
		}
	}

	ut->ffi_type_def.type = FFI_TYPE_STRUCT;
	ut->ffi_type_def.elements = ut->ffi_elements;
	ut->ffi_type_def.size = ut->size;
	ut->ffi_type_def.alignment = (unsigned short)ut->alignment;

	if (ut->name) {
		ffi_ht_set_ptr(ctx, ctx->unions, ut->name, ut);
	}

	return 0;
}

int ffi_union_add_field(FFI_Context *ctx, FFI_UnionType *ut, const char *name, FFI_Type *type,
						size_t array_count)
{
	if (!ut || !name || !type)
		return -1;

	FFI_StructField *field =
		(FFI_StructField *)ring_state_malloc(ctx->ring_state, sizeof(FFI_StructField));
	if (!field)
		return -1;

	memset(field, 0, sizeof(FFI_StructField));
	field->name = ring_state_malloc(ctx->ring_state, strlen(name) + 1);
	if (!field->name) {
		ring_state_free(ctx->ring_state, field);
		return -1;
	}
	strcpy(field->name, name);

	size_t arr_n = array_count > 0 ? array_count : 1;
	if (type->size > 0 && arr_n > SIZE_MAX / type->size) {
		ring_state_free(ctx->ring_state, field->name);
		ring_state_free(ctx->ring_state, field);
		return -1;
	}

	field->type = type;
	field->offset = 0;
	field->size = type->size * arr_n;
	field->bit_width = 0;
	field->bit_offset = 0;
	field->array_count = array_count;

	if (!ut->fields) {
		ut->fields = field;
	} else {
		FFI_StructField *last = ut->fields;
		while (last->next)
			last = last->next;
		last->next = field;
	}
	ut->field_count++;

	if (field->size > ut->size)
		ut->size = field->size;
	if (type->alignment > ut->alignment)
		ut->alignment = type->alignment;

	return 0;
}

static FFI_StructField *ffi_union_find_field(FFI_UnionType *ut, const char *name)
{
	FFI_StructField *field = ut->fields;
	while (field) {
		if (field->name && strcmp(field->name, name) == 0)
			return field;
		field = field->next;
	}
	return NULL;
}

static FFI_StructField *ffi_struct_find_field(FFI_StructType *st, const char *name)
{
	FFI_StructField *field = st->fields;
	while (field) {
		if (field->name && strcmp(field->name, name) == 0)
			return field;
		field = field->next;
	}
	return NULL;
}

RING_FUNC(ring_cffi_struct)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_struct(name, [[fieldname, type], ...]) requires a name");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *name = RING_API_GETSTRING(1);

	FFI_StructType *st = ffi_struct_define(ctx, name);
	if (!st) {
		RING_API_ERROR("ffi_struct: failed to create struct");
		return;
	}

	if (RING_API_PARACOUNT >= 2 && RING_API_ISLIST(2)) {
		List *fields = RING_API_GETLIST(2);
		int field_count = ring_list_getsize(fields);

		for (int i = 1; i <= field_count; i++) {
			if (!ring_list_islist(fields, i)) {
				RING_API_ERROR("ffi_struct: each field definition must be a [name, type] list");
				return;
			}

			List *field_def = ring_list_getlist(fields, i);
			if (ring_list_getsize(field_def) < 2 || !ring_list_isstring(field_def, 1) ||
				!ring_list_isstring(field_def, 2)) {
				RING_API_ERROR("ffi_struct: each field must contain [name_string, type_string]");
				return;
			}

			const char *field_name = ring_list_getstring(field_def, 1);
			const char *field_type = ring_list_getstring(field_def, 2);

			FFI_Type *type = ffi_type_parse(ctx, field_type);
			if (!type) {
				ffi_set_error(ctx, "ffi_struct: unknown field type '%s' for field '%s'",
							  field_type, field_name);
				RING_API_ERROR(ffi_get_error(ctx));
				return;
			}
			if (ffi_struct_add_field(ctx, st, field_name, type, 0) != 0) {
				RING_API_ERROR("ffi_struct: out of memory adding field");
				return;
			}
		}
	}

	if (ffi_struct_finalize(ctx, st) != 0) {
		RING_API_ERROR(ctx->error_msg[0] ? ffi_get_error(ctx)
										 : "ffi_struct: failed to finalize struct");
		return;
	}

	FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
	if (!type) {
		RING_API_ERROR("ffi_struct: out of memory");
		return;
	}
	memset(type, 0, sizeof(FFI_Type));
	type->kind = FFI_KIND_STRUCT;
	type->info.struct_type = st;
	type->ffi_type_ptr = &st->ffi_type_def;
	type->size = st->size;
	type->alignment = st->alignment;

	RING_API_RETMANAGEDCPOINTER(type, "FFI_Type", ffi_gc_free_type);
}

RING_FUNC(ring_cffi_struct_new)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_struct_new(struct_type) requires a struct type");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	FFI_Type *type = (FFI_Type *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);

	if (!type || type->kind != FFI_KIND_STRUCT) {
		RING_API_ERROR("ffi_struct_new: parameter must be a struct type");
		return;
	}

	void *ptr = ffi_alloc(ctx, type);
	if (!ptr) {
		RING_API_ERROR(ffi_get_error(ctx));
		return;
	}

	RING_API_RETMANAGEDCPOINTER(ptr, "FFI_Struct", ffi_gc_free_ptr);
}

RING_FUNC(ring_cffi_field)
{
	if (RING_API_PARACOUNT < 3) {
		RING_API_ERROR("ffi_field(ptr, type, fieldname) requires 3 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISCPOINTER(2) || !RING_API_ISSTRING(3)) {
		RING_API_ERROR("ffi_field: invalid parameters");
		return;
	}

	List *pList1 = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList1, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_field: null pointer");
		return;
	}

	List *pList2 = RING_API_GETLIST(2);
	FFI_Type *type = (FFI_Type *)ring_list_getpointer(pList2, RING_CPOINTER_POINTER);
	if (!type) {
		RING_API_ERROR("ffi_field: invalid type");
		return;
	}

	const char *field_path = RING_API_GETSTRING(3);
	size_t path_len = strlen(field_path);
	char stack_buf[256];
	char *path_buf = stack_buf;
	bool heap_buf = false;
	if (path_len >= sizeof(stack_buf)) {
		path_buf = (char *)malloc(path_len + 1);
		if (!path_buf) {
			RING_API_ERROR("ffi_field: out of memory");
			return;
		}
		heap_buf = true;
	}
	memcpy(path_buf, field_path, path_len + 1);

	void *cur_ptr = ptr;
	FFI_Type *cur_type = type;
	char *segment = path_buf;
	char *dot;

	while (segment && *segment) {
		dot = strchr(segment, '.');
		if (dot)
			*dot = '\0';

		if (cur_type->kind == FFI_KIND_STRUCT) {
			FFI_StructType *st = cur_type->info.struct_type;
			if (!st) {
				if (heap_buf)
					free(path_buf);
				RING_API_ERROR("ffi_field: invalid struct type");
				return;
			}
			FFI_StructField *field = ffi_struct_find_field(st, segment);
			if (!field) {
				if (heap_buf)
					free(path_buf);
				RING_API_ERROR("ffi_field: field not found in struct");
				return;
			}
			if (field->is_bitfield && field->bit_width > 0) {
				void *field_ptr = (char *)cur_ptr + field->offset;
				char tag[64];
				snprintf(tag, sizeof(tag), "%s_%d_%d_%d", FFI_BITFIELD_TYPE_TAG,
						 (int)field->type->kind, (int)field->bit_offset, (int)field->bit_width);
				if (heap_buf)
					free(path_buf);
				RING_API_RETCPOINTER(field_ptr, tag);
				return;
			}
			cur_ptr = (char *)cur_ptr + field->offset;
			cur_type = field->type;
		} else if (cur_type->kind == FFI_KIND_UNION) {
			FFI_UnionType *ut = cur_type->info.union_type;
			if (!ut) {
				if (heap_buf)
					free(path_buf);
				RING_API_ERROR("ffi_field: invalid union type");
				return;
			}
			FFI_StructField *ufield = ffi_union_find_field(ut, segment);
			if (!ufield) {
				if (heap_buf)
					free(path_buf);
				RING_API_ERROR("ffi_field: field not found in union");
				return;
			}
			if (ufield->is_bitfield && ufield->bit_width > 0) {
				char tag[64];
				snprintf(tag, sizeof(tag), "%s_%d_%d_%d", FFI_BITFIELD_TYPE_TAG,
						 (int)ufield->type->kind, (int)ufield->bit_offset, (int)ufield->bit_width);
				if (heap_buf)
					free(path_buf);
				RING_API_RETCPOINTER(cur_ptr, tag);
				return;
			}
			cur_type = ufield->type;
		} else {
			if (!dot) {
				if (heap_buf)
					free(path_buf);
				RING_API_RETCPOINTER(cur_ptr, "FFI_Ptr");
				return;
			}
			if (heap_buf)
				free(path_buf);
			RING_API_ERROR("ffi_field: intermediate field is not a struct or union");
			return;
		}

		segment = dot ? dot + 1 : NULL;
	}

	if (heap_buf)
		free(path_buf);
	RING_API_RETCPOINTER(cur_ptr, "FFI_Ptr");
}

RING_FUNC(ring_cffi_field_offset)
{
	if (RING_API_PARACOUNT < 2) {
		RING_API_ERROR("ffi_field_offset(type, fieldname) requires 2 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_field_offset: invalid parameters");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	FFI_Type *type = (FFI_Type *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!type) {
		RING_API_ERROR("ffi_field_offset: first parameter must be a struct or union type");
		return;
	}

	const char *field_path = RING_API_GETSTRING(2);
	size_t path_len = strlen(field_path);
	char stack_buf[256];
	char *path_buf = stack_buf;
	bool heap_buf = false;
	if (path_len >= sizeof(stack_buf)) {
		path_buf = (char *)malloc(path_len + 1);
		if (!path_buf) {
			RING_API_ERROR("ffi_field_offset: out of memory");
			return;
		}
		heap_buf = true;
	}
	memcpy(path_buf, field_path, path_len + 1);

	FFI_Type *cur_type = type;
	size_t cumulative_offset = 0;
	char *segment = path_buf;
	char *dot;

	while (segment && *segment) {
		dot = strchr(segment, '.');
		if (dot)
			*dot = '\0';

		if (cur_type->kind == FFI_KIND_STRUCT) {
			FFI_StructType *st = cur_type->info.struct_type;
			if (!st) {
				if (heap_buf)
					free(path_buf);
				RING_API_RETNUMBER(-1);
				return;
			}
			FFI_StructField *field = ffi_struct_find_field(st, segment);
			if (!field) {
				if (heap_buf)
					free(path_buf);
				RING_API_RETNUMBER(-1);
				return;
			}
			cumulative_offset += field->offset;
			cur_type = field->type;
		} else if (cur_type->kind == FFI_KIND_UNION) {
			FFI_UnionType *ut = cur_type->info.union_type;
			if (!ut) {
				if (heap_buf)
					free(path_buf);
				RING_API_RETNUMBER(-1);
				return;
			}
			FFI_StructField *ufield = ffi_union_find_field(ut, segment);
			if (!ufield) {
				if (heap_buf)
					free(path_buf);
				RING_API_RETNUMBER(-1);
				return;
			}
			cur_type = ufield->type;
		} else {
			if (heap_buf)
				free(path_buf);
			RING_API_RETNUMBER(-1);
			return;
		}

		segment = dot ? dot + 1 : NULL;
	}

	if (heap_buf)
		free(path_buf);
	RING_API_RETNUMBER((double)cumulative_offset);
}

RING_FUNC(ring_cffi_struct_size)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_struct_size(struct_type) requires 1 parameter");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	FFI_Type *type = (FFI_Type *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!type || type->kind != FFI_KIND_STRUCT) {
		RING_API_ERROR("ffi_struct_size: parameter must be a struct type");
		return;
	}

	RING_API_RETNUMBER((double)type->size);
}

RING_FUNC(ring_cffi_enum)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_enum(name, [[constname, value], ...]) requires a name");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *name = RING_API_GETSTRING(1);

	FFI_EnumType *et = (FFI_EnumType *)ring_state_malloc(ctx->ring_state, sizeof(FFI_EnumType));
	if (!et) {
		RING_API_ERROR("ffi_enum: out of memory");
		return;
	}
	memset(et, 0, sizeof(FFI_EnumType));
	ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, et, ffi_gc_free_enum);

	et->name = ring_state_malloc(ctx->ring_state, strlen(name) + 1);
	if (!et->name) {
		RING_API_ERROR("ffi_enum: out of memory");
		return;
	}
	strcpy(et->name, name);

	if (RING_API_PARACOUNT >= 2 && RING_API_ISLIST(2)) {
		List *consts = RING_API_GETLIST(2);
		int const_count = ring_list_getsize(consts);
		int64_t auto_value = 0;

		for (int i = 1; i <= const_count; i++) {
			if (!ring_list_islist(consts, i))
				continue;

			List *const_def = ring_list_getlist(consts, i);
			int def_size = ring_list_getsize(const_def);
			if (def_size < 1 || !ring_list_isstring(const_def, 1))
				continue;

			const char *const_name = ring_list_getstring(const_def, 1);
			int64_t value = auto_value;

			if (def_size >= 2 && ring_list_isdouble(const_def, 2)) {
				value = (int64_t)ring_list_getdouble(const_def, 2);
			}

			FFI_EnumConst *ec =
				(FFI_EnumConst *)ring_state_malloc(ctx->ring_state, sizeof(FFI_EnumConst));
			if (ec) {
				memset(ec, 0, sizeof(FFI_EnumConst));
				ec->name = ring_state_malloc(ctx->ring_state, strlen(const_name) + 1);
				if (ec->name)
					strcpy(ec->name, const_name);
				ec->value = value;

				if (!et->constants) {
					et->constants = ec;
				} else {
					FFI_EnumConst *last = et->constants;
					while (last->next)
						last = last->next;
					last->next = ec;
				}
				et->const_count++;
			}

			auto_value = value + 1;
		}
	}

	ffi_ht_set_ptr(ctx, ctx->enums, name, et);

	RING_API_RETCPOINTER(et, "FFI_Enum");
}

RING_FUNC(ring_cffi_enum_value)
{
	if (RING_API_PARACOUNT < 2) {
		RING_API_ERROR("ffi_enum_value(enum, name) requires 2 parameters");
		return;
	}

	if (!RING_API_ISCPOINTER(1) || !RING_API_ISSTRING(2)) {
		RING_API_ERROR("ffi_enum_value: enum must be an enum type, name must be a string");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	void *ptr = ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!ptr) {
		RING_API_ERROR("ffi_enum_value: invalid enum type");
		return;
	}

	FFI_EnumType *et = NULL;
	const char *ctype = ring_list_getstring(pList, RING_CPOINTER_TYPE);
	if (ctype && strcmp(ctype, "FFI_Type") == 0) {
		FFI_Type *type = (FFI_Type *)ptr;
		if (type->kind == FFI_KIND_ENUM) {
			et = type->info.enum_type;
		}
	} else if (ctype && strcmp(ctype, "FFI_Enum") == 0) {
		et = (FFI_EnumType *)ptr;
	}

	if (!et) {
		RING_API_ERROR("ffi_enum_value: parameter is not an enum type");
		return;
	}

	const char *name = RING_API_GETSTRING(2);

	FFI_EnumConst *ec = et->constants;
	while (ec) {
		if (ec->name && strcmp(ec->name, name) == 0) {
			RING_API_RETNUMBER((double)ec->value);
			return;
		}
		ec = ec->next;
	}

	RING_API_RETNUMBER(-1);
}

RING_FUNC(ring_cffi_union)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISSTRING(1)) {
		RING_API_ERROR("ffi_union(name, [[fieldname, type], ...]) requires a name");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	const char *name = RING_API_GETSTRING(1);

	FFI_UnionType *ut = (FFI_UnionType *)ring_state_malloc(ctx->ring_state, sizeof(FFI_UnionType));
	if (!ut) {
		RING_API_ERROR("ffi_union: out of memory");
		return;
	}
	memset(ut, 0, sizeof(FFI_UnionType));
	ring_list_addcustomringpointer_gc(ctx->ring_state, ctx->gc_list, ut, ffi_gc_free_union_type);

	ut->name = (char *)ring_state_malloc(ctx->ring_state, strlen(name) + 1);
	if (!ut->name) {
		RING_API_ERROR("ffi_union: out of memory");
		return;
	}
	strcpy(ut->name, name);

	if (RING_API_PARACOUNT >= 2 && RING_API_ISLIST(2)) {
		List *fields = RING_API_GETLIST(2);
		int field_count = ring_list_getsize(fields);

		for (int i = 1; i <= field_count; i++) {
			if (!ring_list_islist(fields, i)) {
				RING_API_ERROR("ffi_union: each field definition must be a [name, type] list");
				return;
			}

			List *field_def = ring_list_getlist(fields, i);
			if (ring_list_getsize(field_def) < 2 || !ring_list_isstring(field_def, 1) ||
				!ring_list_isstring(field_def, 2)) {
				RING_API_ERROR("ffi_union: each field must contain [name_string, type_string]");
				return;
			}

			const char *field_name = ring_list_getstring(field_def, 1);
			const char *field_type = ring_list_getstring(field_def, 2);

			FFI_Type *type = ffi_type_parse(ctx, field_type);
			if (!type) {
				ffi_set_error(ctx, "ffi_union: unknown field type '%s' for field '%s'", field_type,
							  field_name);
				RING_API_ERROR(ffi_get_error(ctx));
				return;
			}
			if (ffi_union_add_field(ctx, ut, field_name, type, 0) != 0) {
				RING_API_ERROR("ffi_union: out of memory adding field");
				return;
			}
		}
	}

	ffi_union_finalize(ctx, ut);

	FFI_Type *type = (FFI_Type *)ring_state_malloc(ctx->ring_state, sizeof(FFI_Type));
	if (!type) {
		RING_API_ERROR("ffi_union: out of memory");
		return;
	}
	memset(type, 0, sizeof(FFI_Type));
	type->kind = FFI_KIND_UNION;
	type->info.union_type = ut;
	type->ffi_type_ptr = ut->ffi_elements ? &ut->ffi_type_def : &ffi_type_void;
	type->size = ut->size;
	type->alignment = ut->alignment;

	RING_API_RETMANAGEDCPOINTER(type, "FFI_Type", ffi_gc_free_type);
}

RING_FUNC(ring_cffi_union_new)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_union_new(union_type) requires a union type");
		return;
	}

	FFI_Context *ctx = get_or_create_context(pPointer);
	if (!ctx) {
		RING_API_ERROR("Out of memory creating FFI context");
		return;
	}
	List *pList = RING_API_GETLIST(1);
	FFI_Type *type = (FFI_Type *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);

	if (!type || type->kind != FFI_KIND_UNION) {
		RING_API_ERROR("ffi_union_new: parameter must be a union type");
		return;
	}

	void *ptr = ffi_alloc(ctx, type);
	if (!ptr) {
		RING_API_ERROR(ffi_get_error(ctx));
		return;
	}

	RING_API_RETMANAGEDCPOINTER(ptr, "FFI_Union", ffi_gc_free_ptr);
}

RING_FUNC(ring_cffi_union_size)
{
	if (RING_API_PARACOUNT < 1 || !RING_API_ISCPOINTER(1)) {
		RING_API_ERROR("ffi_union_size(union_type) requires 1 parameter");
		return;
	}

	List *pList = RING_API_GETLIST(1);
	FFI_Type *type = (FFI_Type *)ring_list_getpointer(pList, RING_CPOINTER_POINTER);
	if (!type || type->kind != FFI_KIND_UNION) {
		RING_API_ERROR("ffi_union_size: parameter must be a union type");
		return;
	}

	RING_API_RETNUMBER((double)type->size);
}
