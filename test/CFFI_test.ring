/*
 * CFFI Extension Test Suite
 * Tests all functionality of the Ring CFFI library
 */

load "stdlibcore.ring"

arch = getarch()
osDir = ""
archDir = ""
libName = ""
libVariant = ""

if isWindows()
	osDir = "windows"
	libName = "ring_cffi.dll"
	if arch = "x64"
		archDir = "amd64"
	but arch = "arm64"
		archDir = "arm64"
	but arch = "x86"
		archDir = "i386"
	else
		raise("Unsupported Windows architecture: " + arch)
	ok
but isLinux()
	osDir = "linux"
	libName = "libring_cffi.so"
	if arch = "x64"
		archDir = "amd64"
	but arch = "arm64"
		archDir = "arm64"
	else
		raise("Unsupported Linux architecture: " + arch)
	ok
	if isMusl()
		libVariant = "musl/"
	ok
but isFreeBSD()
	osDir = "freebsd"
	libName = "libring_cffi.so"
	if arch = "x64"
		archDir = "amd64"
	but arch = "arm64"
		archDir = "arm64"
	else
		raise("Unsupported FreeBSD architecture: " + arch)
	ok
but isMacOSX()
	osDir = "macos"
	libName = "libring_cffi.dylib"
	if arch = "x64"
		archDir = "amd64"
	but arch = "arm64"
		archDir = "arm64"
	else
		raise("Unsupported macOS architecture: " + arch)
	ok
else
	raise("Unsupported OS! You need to build the library for your OS.")
ok

loadlib("../lib/" + osDir + "/" + libVariant + archDir + "/" + libName)

load "../src/cffi.ring"

func main
	new CFFITest()

func isMusl
	cOutput = systemCmd("sh -c 'ldd 2>&1'")
	return substr(cOutput, "musl") > 0

func cmp_int pA, pB
	return cffi_get(pA, "int") - cffi_get(pB, "int")

class CFFITest

	nTestsRun = 0
	nTestsFailed = 0
	oFFI = NULL
	cLibcPath = ""
	cTestDir = "cffi_test_data"

	func init
		? "Setting up test environment..."
		setupTestData()
		detectLibc()
		? "Test environment ready." + nl
		runAllTests()

	func setupTestData
		if isWindows()
			system("rmdir /s /q " + cTestDir + " 2>nul")
			system("mkdir " + cTestDir)
		else
			system("rm -rf " + cTestDir + " 2>/dev/null")
			system("mkdir -p " + cTestDir)
		ok
		write(cTestDir + "/hello.txt", "Hello from CFFI test!")
		write(cTestDir + "/binary.bin", char(0) + char(1) + char(255) + char(128))

	func cleanup
		if isWindows()
			system("rmdir /s /q " + cTestDir + " 2>nul")
		else
			system("rm -rf " + cTestDir + " 2>/dev/null")
		ok

	func assert(condition, message)
		if !condition
			raise("Assertion Failed: " + message)
		ok

	func assertEq(actual, expected, message)
		if actual != expected
			raise("Assertion Failed: " + message + " - expected: " + expected + " got: " + actual)
		ok

	func assertIsPointer(val, message)
		if !isPointer(val)
			raise("Assertion Failed: " + message + " - expected pointer")
		ok

	func run(testName, methodName)
		nTestsRun++
		see "  " + testName + "..."
		try
			call methodName()
			see " [PASS]" + nl
		catch
			nTestsFailed++
			see " [FAIL]" + nl
			see "    -> " + cCatchError + nl
		done

	func detectLibc
		if isWindows()
			cLibcPath = "msvcrt.dll"
		but isLinux()
			cLibcPath = "libc.so.6"
		but isFreeBSD()
			cLibcPath = "libc.so.7"
		but isMacOSX()
			cLibcPath = "libSystem.B.dylib"
		else
			raise("Unknown OS for libc detection")
		ok

	func detectLibm
		# NULL = no libm on this platform (by-value struct ARG test uses cabs)
		if isWindows()
			return NULL
		but isFreeBSD()
			return "libm.so.5"
		but isMacOSX()
			return cLibcPath
		else
			return "libm.so.6"
		ok

	func runAllTests
		? "========================================"
		? "     Ring CFFI Extension Test Suite     "
		? "========================================" + nl

		? "Testing Library Loading..."
		run("test_load_libc", :test_load_libc)
		run("test_load_nonexistent", :test_load_nonexistent)
		? ""

		? "Testing Function Creation & Invocation..."
		run("test_strlen", :test_strlen)
		run("test_strcpy", :test_strcpy)
		run("test_strcmp", :test_strcmp)
		run("test_memset", :test_memset)
		run("test_memcpy", :test_memcpy)
		run("test_atoi", :test_atoi)
		run("test_atof", :test_atof)
		run("test_sprintf", :test_sprintf)
		? ""

		? "Testing Memory Allocation..."
		run("test_alloc_int", :test_alloc_int)
		run("test_alloc_double", :test_alloc_double)
		run("test_alloc_array", :test_alloc_array)
		run("test_alloc_string", :test_alloc_string)
		? ""

		? "Testing Pointer Operations..."
		run("test_nullptr", :test_nullptr)
		run("test_isnull", :test_isnull)
		run("test_ptr_get_set_int", :test_ptr_get_set_int)
		run("test_ptr_get_set_double", :test_ptr_get_set_double)
		run("test_ptr_get_set_i64", :test_ptr_get_set_i64)
		run("test_i64_array_index", :test_i64_array_index)
		run("test_ptr_offset", :test_ptr_offset)
		run("test_deref", :test_deref)
		run("test_cast", :test_cast)
		? ""

		? "Testing String Operations..."
		run("test_cffi_string", :test_cffi_string)
		run("test_cffi_tostring", :test_cffi_tostring)
		run("test_string_array", :test_string_array)
		run("test_wstring", :test_wstring)
		? ""

		? "Testing Symbol Resolution..."
		run("test_sym", :test_sym)
		run("test_sym_nonexistent", :test_sym_nonexistent)
		? ""

		? "Testing Function Pointers..."
		run("test_funcptr", :test_funcptr)
		run("test_funcptr_from_library", :test_funcptr_from_library)
		? ""

		? "Testing Struct Operations..."
		run("test_struct_define", :test_struct_define)
		run("test_struct_new", :test_struct_new)
		run("test_struct_field_get_set", :test_struct_field_get_set)
		run("test_struct_field_offset", :test_struct_field_offset)
		run("test_struct_size", :test_struct_size)
		run("test_nested_struct", :test_nested_struct)
		run("test_struct_cdef_function", :test_struct_cdef_function)
		run("test_nested_field_dot", :test_nested_field_dot)
		run("test_bitfield_cdef", :test_bitfield_cdef)
		? ""

		? "Testing Struct By-Value..."
		run("test_byval_div_return", :test_byval_div_return)
		run("test_byval_ldiv_return", :test_byval_ldiv_return)
		# lldiv is not exported by legacy msvcrt.dll on Windows
		pLldivProbe = new FFI(cLibcPath)
		if !cffi_isnull(pLldivProbe.sym("lldiv"))
			run("test_byval_lldiv_return", :test_byval_lldiv_return)
		ok
		cLibmPath = detectLibm()
		if !isNull(cLibmPath)
			pLibm = new FFI(cLibmPath)
			if !cffi_isnull(pLibm.sym("cabs"))
				run("test_byval_cabs_arg", :test_byval_cabs_arg)
			ok
		ok
		? ""

		? "Testing Union Operations..."
		run("test_union_define", :test_union_define)
		run("test_union_new", :test_union_new)
		run("test_union_size", :test_union_size)
		run("test_union_cdef_type_punning", :test_union_cdef_type_punning)
		? ""

		? "Testing Enum Operations..."
		run("test_enum_define", :test_enum_define)
		run("test_enum_value", :test_enum_value)
		? ""

		? "Testing Callbacks..."
		run("test_callback_simple", :test_callback_simple)
		run("test_callback_with_args", :test_callback_with_args)
		run("test_callback_qsort", :test_callback_qsort)
		? ""

		? "Testing Variadic Functions..."
		run("test_varfunc_sprintf", :test_varfunc_sprintf)
		? ""

		? "Testing C Definition Parser..."
		run("single function declaration", :test_single_function)
		run("multiple function declarations", :test_multiple_functions)
		run("function with void parameter", :test_function_void_param)
		run("function with pointer parameters", :test_function_pointer_params)
		run("function with multiple parameters", :test_function_multiple_params)
		run("function with const char*", :test_function_const_char_star)
		run("variadic function declaration", :test_variadic_function)
		run("double return type function", :test_double_return_function)
		run("void return type function", :test_void_return_function)
		run("long return type function", :test_long_return_function)
		run("simple struct with int fields", :test_struct_simple)
		run("struct with mixed field types", :test_struct_mixed_types)
		run("struct with pointer field", :test_struct_pointer_field)
		run("struct with array field", :test_struct_array_field)
		run("multiple struct declarations", :test_struct_multiple)
		run("struct with bitfield", :test_struct_bitfield)
		run("struct with function pointer field", :test_struct_func_pointer_field)
		run("simple union", :test_union_simple)
		run("union with mixed types", :test_union_mixed)
		run("multiple unions", :test_union_multiple)
		run("enum with explicit values", :test_enum_explicit_values)
		run("enum with auto-increment", :test_enum_auto_increment)
		run("enum with mixed explicit/auto", :test_enum_mixed_auto_explicit)
		run("simple typedef", :test_typedef_simple)
		run("multiple typedefs", :test_typedef_multiple)
		run("typedef struct", :test_typedef_struct)
		run("typedef union", :test_typedef_union)
		run("typedef enum", :test_typedef_enum)
		run("function pointer typedef", :test_typedef_func_pointer)
		run("array typedef", :test_typedef_array)
		run("unsigned types", :test_unsigned_types)
		run("signed type", :test_signed_type)
		run("long long type", :test_long_long)
		run("long double type", :test_long_double)
		run("line comments", :test_line_comment)
		run("block comments", :test_block_comment)
		run("NULL lib struct", :test_null_lib_struct)
		run("NULL lib functions", :test_null_lib_functions)
		run("mixed struct and function", :test_mixed_struct_and_function)
		run("mixed enum and struct", :test_mixed_enum_struct)
		run("mixed all types", :test_mixed_all_types)
		run("extra whitespace", :test_extra_whitespace)
		run("compact declaration", :test_compact_declaration)
		run("double and triple pointers", :test_deep_pointers)
		run("opaque pointer typedef", :test_opaque_pointer)
		run("array of pointers", :test_array_of_pointers)
		run("nested structs", :test_nested_structs)
		run("forward declarations", :test_forward_declarations)
		run("calling conventions (ignored keywords)", :test_calling_conventions)
		run("anonymous unions", :test_anonymous_unions)
		? ""

		? "Testing Error Handling..."
		run("test_errno", :test_errno)
		run("test_strerror", :test_strerror)
		run("test_error_typeof_unknown", :test_error_typeof_unknown)
		run("test_error_null_ptr_get", :test_error_null_ptr_get)
		run("test_error_field_nonexistent", :test_error_field_nonexistent)
		? ""

		? "Testing OOP FFI Class..."
		run("test_ffi_class_load", :test_ffi_class_load)
		run("test_ffi_class_library", :test_ffi_class_library)
		run("test_ffi_class_cFunc", :test_ffi_class_cFunc)
		run("test_ffi_class_funcPtr", :test_ffi_class_funcPtr)
		run("test_ffi_class_invoke", :test_ffi_class_invoke)
		run("test_invoke_no_args", :test_invoke_no_args)
		run("test_ffi_class_varFunc", :test_ffi_class_varFunc)
		run("test_ffi_class_varcall", :test_ffi_class_varcall)
		run("test_ffi_class_alloc", :test_ffi_class_alloc)
		run("test_ffi_class_allocArray", :test_ffi_class_allocArray)
		run("test_ffi_class_sizeof", :test_ffi_class_sizeof)
		run("test_ffi_class_nullptr", :test_ffi_class_nullptr)
		run("test_ffi_class_isNullPtr", :test_ffi_class_isNullPtr)
		run("test_ffi_class_ptrGet", :test_ffi_class_ptrGet)
		run("test_ffi_class_ptrSet", :test_ffi_class_ptrSet)
		run("test_ffi_class_i64GetSet", :test_ffi_class_i64GetSet)
		run("test_ffi_class_deref", :test_ffi_class_deref)
		run("test_ffi_class_derefTyped", :test_ffi_class_derefTyped)
		run("test_derefTyped", :test_derefTyped)
		run("test_ffi_class_offset", :test_ffi_class_offset)
		run("test_ffi_class_string", :test_ffi_class_string)
		run("test_ffi_class_toString", :test_ffi_class_toString)
		run("test_ffi_class_sym", :test_ffi_class_sym)
		run("test_ffi_class_struct", :test_ffi_class_struct)
		run("test_ffi_class_structNew", :test_ffi_class_structNew)
		run("test_ffi_class_fieldPtr", :test_ffi_class_fieldPtr)
		run("test_ffi_class_field", :test_ffi_class_field)
		run("test_ffi_class_fieldOffset", :test_ffi_class_fieldOffset)
		run("test_ffi_class_structSize", :test_ffi_class_structSize)
		run("test_ffi_class_union", :test_ffi_class_union)
		run("test_ffi_class_unionNew", :test_ffi_class_unionNew)
		run("test_ffi_class_unionSize", :test_ffi_class_unionSize)
		run("test_ffi_class_enum", :test_ffi_class_enum)
		run("test_ffi_class_enumValue", :test_ffi_class_enumValue)
		run("test_ffi_class_callback", :test_ffi_class_callback)
		run("test_ffi_class_cdef", :test_ffi_class_cdef)
		run("test_ffi_class_errno", :test_ffi_class_errno)
		run("test_ffi_class_strerror", :test_ffi_class_strerror)
		? ""

		? "Testing sizeof..."
		run("test_sizeof_int", :test_sizeof_int)
		run("test_sizeof_double", :test_sizeof_double)
		run("test_sizeof_pointer", :test_sizeof_pointer)
		run("test_sizeof_char", :test_sizeof_char)
		run("test_sizeof_long", :test_sizeof_long)
		? ""

		? "Testing Dynamic Binding..."
		run("test_cffi_bind_single", :test_cffi_bind_single)
		run("test_cffi_bind_batch", :test_cffi_bind_batch)
		run("test_bind_method", :test_bind_method)
		run("test_bind_native", :test_bind_native)
		run("test_bind_all", :test_bind_all)
		run("test_bind_2param", :test_bind_2param)
		run("test_bind_3param", :test_bind_3param)
		run("test_bind_double_ret", :test_bind_double_ret)
		run("test_bind_variadic_bindAll", :test_bind_variadic_bindAll)
		run("test_bind_variadic_call_int", :test_bind_variadic_call_int)
		run("test_bind_variadic_call_str", :test_bind_variadic_call_str)
		run("test_bind_variadic_call_double", :test_bind_variadic_call_double)
		run("test_bind_variadic_snprintf", :test_bind_variadic_snprintf)
		run("test_bind_variadic_mixed_batch", :test_bind_variadic_mixed_batch)
		? ""

		? "Testing ABI Selection..."
		run("test_abi_default_explicit", :test_abi_default_explicit)
		run("test_abi_invalid", :test_abi_invalid)
		run("test_abi_set_abi", :test_abi_set_abi)
		? ""

		? "Testing C99 Complex Types..."
		run("test_complex_sizeof", :test_complex_sizeof)
		run("test_complex_byval_arg", :test_complex_byval_arg)
		run("test_complex_byval_return", :test_complex_byval_return)
		run("test_complex_callback_create", :test_complex_callback_create)
		run("test_complex_cstruct_field", :test_complex_cstruct_field)
		? ""

		? "Testing 128-bit Integers..."
		run("test_int128_sizeof", :test_int128_sizeof)
		run("test_int128_set_get", :test_int128_set_get)
		run("test_int128_divide", :test_int128_divide)
		? ""

		? "Testing Long Double Precision..."
		run("test_long_double_bridge", :test_long_double_bridge)
		run("test_long_double_string_arg", :test_long_double_string_arg)
		? ""

		? "Testing Call Plans..."
		run("test_call_plan_loop", :test_call_plan_loop)
		? ""

		? "Testing Regression Fixes..."
		run("test_cdef_struct_inline_array_layout", :test_cdef_struct_inline_array_layout)
		run("test_cdef_bitfield_signed_and_zerowidth", :test_cdef_bitfield_signed_and_zerowidth)
		run("test_cdef_typedef_alias_and_qualifiers", :test_cdef_typedef_alias_and_qualifiers)
		run("test_cdef_enum_type_and_hex", :test_cdef_enum_type_and_hex)
		run("test_cdef_union_layout_and_typeof", :test_cdef_union_layout_and_typeof)
		run("test_cdef_pending_abi_reset", :test_cdef_pending_abi_reset)
		run("test_cdef_many_params_and_paren_name", :test_cdef_many_params_and_paren_name)
		run("test_bind_all_idempotent", :test_bind_all_idempotent)
		run("test_i64_unsigned_and_validation", :test_i64_unsigned_and_validation)
		run("test_callback_invoke_direct", :test_callback_invoke_direct)
		run("test_callback_no_stale_return", :test_callback_no_stale_return)
		run("test_callback_long_signature", :test_callback_long_signature)
		run("test_callback_string_return_reuses_buffer", :test_callback_string_return_reuses_buffer)
		run("test_set_callback_in_struct", :test_set_callback_in_struct)
		run("test_set_pointer_invalid_raises", :test_set_pointer_invalid_raises)
		run("test_set_pointer_string_reuses_buffer", :test_set_pointer_string_reuses_buffer)
		run("test_invoke_plain_list_for_ptr_raises", :test_invoke_plain_list_for_ptr_raises)
		run("test_struct_invalid_field_raises", :test_struct_invalid_field_raises)
		run("test_wstring_utf8_roundtrip", :test_wstring_utf8_roundtrip)
		run("test_deref_int128_and_null_tostring", :test_deref_int128_and_null_tostring)
		run("test_complex_callback_invoke", :test_complex_callback_invoke)
		run("test_temp_string_and_struct_return_loop", :test_temp_string_and_struct_return_loop)
		run("test_interior_pointer_return_survives_temp_string", :test_interior_pointer_return_survives_temp_string)
		run("test_cdef_union_inline_array_layout", :test_cdef_union_inline_array_layout)
		run("test_variadic_double_promotion", :test_variadic_double_promotion)
		run("test_cdef_unknown_field_type_rejected", :test_cdef_unknown_field_type_rejected)
		run("test_highlevel_inline_array_fields", :test_highlevel_inline_array_fields)
		? ""

		# Cleanup
		cleanup()

		? "========================================"
		? "Test Summary:"
		? "  Total Tests: " + nTestsRun
		? "  Passed: " + (nTestsRun - nTestsFailed)
		? "  Failed: " + nTestsFailed
		? "========================================"
		if nTestsFailed = 0
			? "SUCCESS: All tests passed!"
		else
			? "FAILURE: Some tests did not pass."
		ok

		shutdown(nTestsFailed)

	# ==================== Library Loading Tests ====================

	func test_load_libc
		oFFI = new FFI
		oFFI.loadLib(cLibcPath)
		assert(oFFI.library() != NULL, "Library should be loaded")

	func test_load_nonexistent
		try
			oBad = new FFI
			oBad.loadLib("nonexistent_lib_12345.so")
		catch
			# Expected
		done
		assert(true, "Should handle nonexistent library gracefully")

	# ==================== Function Creation & Invocation Tests ====================

	func test_strlen
		pStr = cffi_string("Hello, World!")
		oFunc = cffi_func(oFFI.library(), "strlen", "int", ["ptr"])
		nLen = cffi_invoke(oFunc, pStr)
		assertEq(nLen, 13, "strlen('Hello, World!') should be 13")

	func test_strcpy
		pDest = cffi_new("char", 64)
		pSrc = cffi_string("CFFI test string")
		oFunc = cffi_func(oFFI.library(), "strcpy", "ptr", ["ptr", "ptr"])
		cffi_invoke(oFunc, pDest, pSrc)
		cResult = cffi_tostring(pDest)
		assertEq(cResult, "CFFI test string", "strcpy should copy string correctly")

	func test_strcmp
		pStr1 = cffi_string("abc")
		pStr2 = cffi_string("abc")
		pStr3 = cffi_string("def")
		oFunc = cffi_func(oFFI.library(), "strcmp", "int", ["ptr", "ptr"])
		nResult1 = cffi_invoke(oFunc, pStr1, pStr2)
		nResult2 = cffi_invoke(oFunc, pStr1, pStr3)
		assertEq(nResult1, 0, "strcmp('abc', 'abc') should be 0")
		assert(nResult2 < 0, "strcmp('abc', 'def') should be negative")

	func test_memset
		pBuf = cffi_new("char", 16)
		oFunc = cffi_func(oFFI.library(), "memset", "ptr", ["ptr", "int", "int"])
		cffi_invoke(oFunc, pBuf, 65, 10)
		cResult = cffi_tostring(pBuf)
		assertEq(left(cResult, 10), "AAAAAAAAAA", "memset should fill buffer with 'A'")

	func test_memcpy
		pSrc = cffi_string("Hello memcpy!")
		pDest = cffi_new("char", 32)
		oFunc = cffi_func(oFFI.library(), "memcpy", "ptr", ["ptr", "ptr", "int"])
		cffi_invoke(oFunc, pDest, pSrc, 14)
		cResult = cffi_tostring(pDest)
		assertEq(cResult, "Hello memcpy!", "memcpy should copy bytes correctly")

	func test_atoi
		pStr = cffi_string("42")
		oFunc = cffi_func(oFFI.library(), "atoi", "int", ["ptr"])
		nResult = cffi_invoke(oFunc, pStr)
		assertEq(nResult, 42, "atoi('42') should be 42")

	func test_atof
		pStr = cffi_string("3.14159")
		oFunc = cffi_func(oFFI.library(), "atof", "double", ["ptr"])
		nResult = cffi_invoke(oFunc, pStr)
		assert(nResult > 3.14 and nResult < 3.15, "atof('3.14159') should be ~3.14159")

	func test_sprintf
		pBuf = cffi_new("char", 64)
		pFmt = cffi_string("Value: %d")
		oFunc = cffi_varfunc(oFFI.library(), "sprintf", "int", ["ptr", "ptr"])
		cffi_varcall(oFunc, pBuf, pFmt, 123)
		cResult = cffi_tostring(pBuf)
		assertEq(cResult, "Value: 123", "sprintf should format string")

	# ==================== Memory Allocation Tests ====================

	func test_alloc_int
		pInt = cffi_new("int")
		assertIsPointer(pInt, "cffi_new('int') should return pointer")
		cffi_set(pInt, "int", 999)
		nVal = cffi_get(pInt, "int")
		assertEq(nVal, 999, "Allocated int should be set and read correctly")

	func test_alloc_double
		pDbl = cffi_new("double")
		assertIsPointer(pDbl, "cffi_new('double') should return pointer")
		cffi_set(pDbl, "double", 3.14159)
		nVal = cffi_get(pDbl, "double")
		assert(nVal > 3.14 and nVal < 3.15, "Allocated double should be set correctly")

	func test_alloc_array
		pArr = cffi_new("int", 5)
		assertIsPointer(pArr, "cffi_new('int', 5) should return pointer")
		for i = 0 to 4
			pElem = cffi_offset(pArr, i * cffi_sizeof("int"))
			cffi_set(pElem, "int", (i + 1) * 10)
		next
		pFirst = cffi_offset(pArr, 0)
		assertEq(cffi_get(pFirst, "int"), 10, "First element should be 10")
		pLast = cffi_offset(pArr, 4 * cffi_sizeof("int"))
		assertEq(cffi_get(pLast, "int"), 50, "Last element should be 50")

	func test_alloc_string
		pStr = cffi_new("char", 32)
		assertIsPointer(pStr, "cffi_new('char', 32) should return pointer")

	# ==================== Pointer Operations Tests ====================

	func test_nullptr
		pNull = cffi_nullptr()
		assert(cffi_isnull(pNull), "nullptr should be null")

	func test_isnull
		pNull = cffi_nullptr()
		assert(cffi_isnull(pNull), "nullptr should be null")
		pInt = cffi_new("int")
		assert(!cffi_isnull(pInt), "Allocated pointer should not be null")

	func test_ptr_get_set_int
		pInt = cffi_new("int")
		cffi_set(pInt, "int", 12345)
		nVal = cffi_get(pInt, "int")
		assertEq(nVal, 12345, "get/set int should work")

	func test_ptr_get_set_double
		pDbl = cffi_new("double")
		cffi_set(pDbl, "double", 2.71828)
		nVal = cffi_get(pDbl, "double")
		assert(nVal > 2.71 and nVal < 2.72, "get/set double should work")

	func test_ptr_get_set_i64
		pI64 = cffi_new("int64")
		cValue = "9223372036854775807" # Max int64
		cffi_set_i64(pI64, cValue)
		cResult = cffi_get_i64(pI64)
		assertEq(cResult, cValue, "get/set i64 should work for max positive")
		
		cValue = "-9223372036854775808" # Min int64
		cffi_set_i64(pI64, cValue)
		cResult = cffi_get_i64(pI64)
		assertEq(cResult, cValue, "get/set i64 should work for min negative")

	func test_i64_array_index
		pArr = cffi_new("int64", 3)
		cffi_set_i64(pArr, "100", 0)
		cffi_set_i64(pArr, "200", 1)
		cffi_set_i64(pArr, "300", 2)
		assertEq(cffi_get_i64(pArr, 0), "100", "i64Get index 0")
		assertEq(cffi_get_i64(pArr, 1), "200", "i64Get index 1")
		assertEq(cffi_get_i64(pArr, 2), "300", "i64Get index 2")

	func test_ptr_offset
		pArr = cffi_new("int", 3)
		nSize = cffi_sizeof("int")
		pElem0 = cffi_offset(pArr, 0)
		pElem1 = cffi_offset(pArr, nSize)
		pElem2 = cffi_offset(pArr, nSize * 2)
		cffi_set(pElem0, "int", 100)
		cffi_set(pElem1, "int", 200)
		cffi_set(pElem2, "int", 300)
		assertEq(cffi_get(pElem0, "int"), 100, "offset element 0")
		assertEq(cffi_get(pElem1, "int"), 200, "offset element 1")
		assertEq(cffi_get(pElem2, "int"), 300, "offset element 2")

	func test_deref
		pInt = cffi_new("int")
		cffi_set(pInt, "int", 777)
		pPtr = cffi_new("ptr")
		cffi_set(pPtr, "ptr", pInt)
		pDeref = cffi_deref(pPtr, "ptr")
		assert(isPointer(pDeref), "cffi_deref with type should return pointer")
		assertEq(cffi_get(pDeref, "int"), 777, "deref'd pointer should resolve to original value")

	func test_cast
		pBuf = cffi_new("char", 32)
		pCast = cffi_cast(pBuf, "int")
		assert(isPointer(pCast), "cffi_cast should return pointer")
		cffi_set(pCast, "int", 0x41414141)
		assertEq(cffi_get(pCast, "int"), 0x41414141, "cast ptr should read/write as int")
		assertEq(cffi_get(pBuf, "char"), 65, "original ptr sees 'A' from int bytes")

	# ==================== String Operations Tests ====================

	func test_cffi_string
		pStr = cffi_string("test string")
		assertIsPointer(pStr, "cffi_string should return pointer")
		cResult = cffi_tostring(pStr)
		assertEq(cResult, "test string", "cffi_string + cffi_tostring roundtrip")

	func test_cffi_tostring
		pStr = cffi_string("Hello CFFI!")
		cResult = cffi_tostring(pStr)
		assertEq(cResult, "Hello CFFI!", "cffi_tostring should read C string")

	func test_string_array
		aStrs = ["hello", "world", "ffi"]
		ppArr = cffi_string_array(aStrs)
		assertIsPointer(ppArr, "cffi_string_array should return pointer")

	func test_wstring
		pW = cffi_wstring("Hello")
		assertIsPointer(pW, "cffi_wstring should return pointer")
		cBack = cffi_wtostring(pW)
		assertEq(cBack, "Hello", "wstring roundtrip should preserve string")

	# ==================== Symbol Resolution Tests ====================

	func test_sym
		pSym = cffi_sym(oFFI.library(), "strlen")
		assertIsPointer(pSym, "cffi_sym('strlen') should return pointer")

	func test_sym_nonexistent
		pSym = cffi_sym(oFFI.library(), "nonexistent_symbol_xyz")
		assert(cffi_isnull(pSym), "cffi_sym of nonexistent symbol should be null")

	# ==================== Function Pointer Tests ====================

	func test_funcptr
		pSym = cffi_sym(oFFI.library(), "atoi")
		oFunc = cffi_funcptr(pSym, "int", ["ptr"])
		pStr = cffi_string("999")
		nResult = cffi_invoke(oFunc, pStr)
		assertEq(nResult, 999, "funcptr + invoke should work")

	func test_funcptr_from_library
		pLib = cffi_load(cLibcPath)
		oFunc = cffi_funcptr(pLib, "atoi", "int", ["ptr"])
		pStr = cffi_string("42")
		nResult = cffi_invoke(oFunc, pStr)
		assertEq(nResult, 42, "funcptr from library handle works")

	# ==================== Struct Operation Tests ====================

	func test_struct_define
		oStruct = cffi_struct("Point", [
			["x", "int"],
			["y", "int"],
			["name", "string"]
		])
		assertIsPointer(oStruct, "cffi_struct should return pointer")

	func test_struct_new
		oStruct = cffi_struct("Vec2", [
			["x", "int"],
			["y", "double"]
		])
		pStruct = cffi_struct_new(oStruct)
		assertIsPointer(pStruct, "cffi_struct_new should return pointer")

	func test_struct_field_get_set
		oStruct = cffi_struct("Data", [
			["x", "int"],
			["y", "double"]
		])
		pStruct = cffi_struct_new(oStruct)
		pX = cffi_field(pStruct, oStruct, "x")
		cffi_set(pX, "int", 42)
		pY = cffi_field(pStruct, oStruct, "y")
		cffi_set(pY, "double", 3.14)
		nX = cffi_get(pX, "int")
		assertEq(nX, 42, "Struct field x should be 42")
		nY = cffi_get(pY, "double")
		assert(nY > 3.13 and nY < 3.15, "Struct field y should be ~3.14")

	func test_struct_field_offset
		oStruct = cffi_struct("AB", [
			["a", "char"],
			["b", "int"]
		])
		nOffsetA = cffi_field_offset(oStruct, "a")
		nOffsetB = cffi_field_offset(oStruct, "b")
		assertEq(nOffsetA, 0, "First field offset should be 0")
		assert(nOffsetB > 0, "Second field offset should be > 0")

	func test_struct_size
		oStruct = cffi_struct("Triple", [
			["a", "int"],
			["b", "int"],
			["c", "int"]
		])
		nSize = cffi_struct_size(oStruct)
		assert(nSize >= 12, "Struct of 3 ints should be at least 12 bytes")

	func test_nested_struct
		oInner = cffi_struct("Inner", [
			["x", "int"],
			["y", "int"]
		])
		oOuter = cffi_struct("Outer", [
			["id", "int"],
			["pos", "ptr"]
		])
		assert(true, "Nested struct definition should not crash")

	func test_struct_cdef_function
		if isWindows()
			oTest = new FFI("kernel32.dll")
			oTest.cdef("
				struct SYSTEMTIME { unsigned short wYear; unsigned short wMonth; unsigned short wDayOfWeek; unsigned short wDay; unsigned short wHour; unsigned short wMinute; unsigned short wSecond; unsigned short wMilliseconds; };
				void GetSystemTime(struct SYSTEMTIME*);
			")
			oTest.bindAll()
			stType = cffi_typeof("SYSTEMTIME")
			pSt = cffi_struct_new(stType)
			GetSystemTime(pSt)
			pYear = cffi_field(pSt, stType, "wYear")
			year = cffi_get(pYear, "unsigned short")
			assert(year >= 2025, "GetSystemTime should return current year")
		else
			oTest = new FFI(cLibcPath)
			oTest.cdef("
				struct timeval { long tv_sec; long tv_usec; };
				int gettimeofday(struct timeval*, void*);
			")
			oTest.bindAll()
			tvType = cffi_typeof("timeval")
			pTv = cffi_struct_new(tvType)
			gettimeofday(pTv, oTest.nullptr())
			pSec = cffi_field(pTv, tvType, "tv_sec")
			sec = cffi_get(pSec, "long")
			assert(sec > 0, "gettimeofday should return positive tv_sec")
		ok

	func test_nested_field_dot
		innerType = cffi_struct("Inner2", [
			["x", "int"],
			["y", "int"]
		])
		outerType = cffi_struct("Outer2", [
			["id", "int"],
			["pos", "Inner2"]
		])
		pOuter = cffi_struct_new(outerType)
		pId = cffi_field(pOuter, outerType, "id")
		cffi_set(pId, "int", 42)
		pX = cffi_field(pOuter, outerType, "pos.x")
		cffi_set(pX, "int", 10)
		pY = cffi_field(pOuter, outerType, "pos.y")
		cffi_set(pY, "int", 20)
		assertEq(cffi_get(cffi_field(pOuter, outerType, "id"), "int"), 42, "nested dot: id")
		assertEq(cffi_get(pX, "int"), 10, "nested dot: pos.x")
		assertEq(cffi_get(pY, "int"), 20, "nested dot: pos.y")
		nOff = cffi_field_offset(outerType, "pos.x")
		assert(nOff > 0, "nested field_offset: pos.x > 0")

	func test_bitfield_cdef
		oTest = new FFI(cLibcPath)
		oTest.cdef("
			struct Flags {
				unsigned int a : 3;
				unsigned int b : 5;
				unsigned int c : 4;
				int normal;
			};
		")
		fType = cffi_typeof("Flags")
		pF = cffi_struct_new(fType)
		pA = cffi_field(pF, fType, "a")
		cffi_set(pA, "int", 5)
		pB = cffi_field(pF, fType, "b")
		cffi_set(pB, "int", 17)
		pC = cffi_field(pF, fType, "c")
		cffi_set(pC, "int", 9)
		pN = cffi_field(pF, fType, "normal")
		cffi_set(pN, "int", 99)
		assertEq(cffi_get(pA, "int"), 5, "bitfield a = 5")
		assertEq(cffi_get(pB, "int"), 17, "bitfield b = 17")
		assertEq(cffi_get(pC, "int"), 9, "bitfield c = 9")
		assertEq(cffi_get(pN, "int"), 99, "normal field after bitfields")
		cffi_set(pA, "int", 7)
		assertEq(cffi_get(pA, "int"), 7, "bitfield a max 7")
		cffi_set(pB, "int", 1)
		assertEq(cffi_get(pA, "int"), 7, "writing b doesn't corrupt a")
		assertEq(cffi_get(pB, "int"), 1, "bitfield b = 1 after overwrite")

	# ==================== Union Operation Tests ====================

	func test_union_define
		oUnion = cffi_union("Number", [
			["i", "int"],
			["d", "double"],
			["c", "char"]
		])
		assertIsPointer(oUnion, "cffi_union should return pointer")

	func test_union_new
		oUnion = cffi_union("Data", [
			["i", "int"],
			["d", "double"]
		])
		pUnion = cffi_union_new(oUnion)
		assertIsPointer(pUnion, "cffi_union_new should return pointer")

	func test_union_size
		oUnion = cffi_union("Mixed", [
			["i", "int"],
			["d", "double"],
			["c", "char"]
		])
		nSize = cffi_union_size(oUnion)
		assert(nSize >= 8, "Union with double should be at least 8 bytes")

	func test_union_cdef_type_punning
		oTest = new FFI(cLibcPath)
		oTest.cdef("
			union IntFloat { int i; float f; };
		")
		uType = cffi_typeof("IntFloat")
		pU = cffi_union_new(uType)
		pI = cffi_field(pU, uType, "i")
		cffi_set(pI, "int", 0x40490FDB)
		pF = cffi_field(pU, uType, "f")
		fVal = cffi_get(pF, "float")
		assert(fVal > 3.14 and fVal < 3.15, "union type pun: int bits -> float value")

	# ==================== Enum Operation Tests ====================

	func test_enum_define
		oEnum = cffi_enum("Color", [
			["RED", 0],
			["GREEN", 1],
			["BLUE", 2]
		])
		assertIsPointer(oEnum, "cffi_enum should return pointer")

	func test_enum_value
		oEnum = cffi_enum("Color", [
			["RED", 0],
			["GREEN", 1],
			["BLUE", 2]
		])
		nRed = cffi_enum_value(oEnum, "RED")
		nGreen = cffi_enum_value(oEnum, "GREEN")
		nBlue = cffi_enum_value(oEnum, "BLUE")
		assertEq(nRed, 0, "First enum value should be 0")
		assertEq(nGreen, 1, "Second enum value should be 1")
		assertEq(nBlue, 2, "Third enum value should be 2")

	# ==================== Callback Tests ====================

	func test_callback_simple
		oCb = cffi_callback("test_callback_handler", "void", ["int"])
		assertIsPointer(oCb, "cffi_callback should return pointer")

	func test_callback_with_args
		oCb = cffi_callback("test_callback_handler2", "int", ["int", "int"])
		assertIsPointer(oCb, "Callback with multiple args should work")

	func test_callback_handler nValue
		see ""

	func test_callback_handler2 a, b
		return a + b

	# ==================== Struct By-Value Tests ====================

	func test_byval_div_return
		oTest = new FFI(cLibcPath)
		oDivDef = cffi_struct("div_t", [["quot", "int"], ["rem", "int"]])
		assertEq(cffi_struct_size(oDivDef), 8, "div_t should be 8 bytes on LP64")
		assertEq(cffi_field_offset(oDivDef, "quot"), 0, "div_t.quot offset")
		assertEq(cffi_field_offset(oDivDef, "rem"), 4, "div_t.rem offset")
		oFunc = cffi_func(oTest.library(), "div", "div_t", ["int", "int"])
		pRes = cffi_invoke(oFunc, [17, 5])
		assertIsPointer(pRes, "div() should return a struct blob pointer")
		assertEq(type(pRes), "div_t", "blob should be tagged with the struct name")
		nQuot = cffi_get(cffi_field(pRes, oDivDef, "quot"), "int")
		nRem = cffi_get(cffi_field(pRes, oDivDef, "rem"), "int")
		assertEq(nQuot, 3, "div(17,5).quot should be 3")
		assertEq(nRem, 2, "div(17,5).rem should be 2")
		pNeg = cffi_invoke(oFunc, [-17, 5])
		assertEq(cffi_get(cffi_field(pNeg, oDivDef, "quot"), "int"), -3, "div(-17,5).quot")
		assertEq(cffi_get(cffi_field(pNeg, oDivDef, "rem"), "int"), -2, "div(-17,5).rem")

	func test_byval_ldiv_return
		oTest = new FFI(cLibcPath)
		oDivDef = cffi_struct("ldiv_t", [["quot", "long"], ["rem", "long"]])
		assertEq(cffi_struct_size(oDivDef), 2 * cffi_sizeof("long"), "ldiv_t layout")
		oFunc = cffi_func(oTest.library(), "ldiv", "ldiv_t", ["long", "long"])
		pRes = cffi_invoke(oFunc, [100000000, 3])
		nQuot = cffi_get(cffi_field(pRes, oDivDef, "quot"), "long")
		nRem = cffi_get(cffi_field(pRes, oDivDef, "rem"), "long")
		assertEq(nQuot, 33333333, "ldiv(100000000,3).quot should be 33333333")
		assertEq(nRem, 1, "ldiv(100000000,3).rem should be 1")

	func test_byval_lldiv_return
		oTest = new FFI(cLibcPath)
		oDivDef = cffi_struct("lldiv_t", [["quot", "long long"], ["rem", "long long"]])
		oFunc = cffi_func(oTest.library(), "lldiv", "lldiv_t", ["long long", "long long"])
		# 64-bit args > 2^53 must be passed as STRINGS (exact bridging)
		pRes = cffi_invoke(oFunc, ["9000000000000000005", "7"])
		assertEq(cffi_get_i64(cffi_field(pRes, oDivDef, "quot")), "1285714285714285715",
			"lldiv big quot (exact 64-bit)")
		assertEq(cffi_get_i64(cffi_field(pRes, oDivDef, "rem")), "0", "lldiv big rem")
		pSmall = cffi_invoke(oFunc, [100, 7])
		assertEq(cffi_get_i64(cffi_field(pSmall, oDivDef, "quot")), "14", "lldiv small quot")
		assertEq(cffi_get_i64(cffi_field(pSmall, oDivDef, "rem")), "2", "lldiv small rem")

	func test_byval_cabs_arg
		# 16-byte struct {double re; double im} passed BY VALUE to libm cabs
		pLibm = cffi_load(detectLibm())
		oCplx = cffi_struct("cplx", [["re", "double"], ["im", "double"]])
		oFunc = cffi_func(pLibm, "cabs", "double", ["cplx"])
		pC = cffi_new("cplx")
		cffi_set(cffi_field(pC, oCplx, "re"), "double", 3.0)
		cffi_set(cffi_field(pC, oCplx, "im"), "double", 4.0)
		nRes = cffi_invoke(oFunc, [pC])
		assert(nRes > 4.99 and nRes < 5.01, "cabs(3+4i) should be 5")
		# mutate the same blob -> value is copied fresh on every call
		cffi_set(cffi_field(pC, oCplx, "re"), "double", 1.0)
		cffi_set(cffi_field(pC, oCplx, "im"), "double", 1.0)
		nRes2 = cffi_invoke(oFunc, [pC])
		assert(nRes2 > 1.41 and nRes2 < 1.42, "cabs(1+1i) should be ~1.414")

	func test_callback_qsort
		oTest = new FFI(cLibcPath)
		pArr = oTest.allocArray("int", 5)
		aVals = [50, 10, 30, 20, 40]
		for i = 0 to 4
			pElem = oTest.offset(pArr, i * oTest.sizeof("int"))
			oTest.ptrSet(pElem, "int", aVals[i + 1])
		next
		oCb = oTest.callback("cmp_int", "int", ["ptr", "ptr"])
		oQsort = oTest.cFunc("qsort", "void", ["ptr", "int", "int", "ptr"])
		oTest.invoke(oQsort, [pArr, 5, oTest.sizeof("int"), oCb])
		assertEq(oTest.ptrGet(oTest.offset(pArr, 0 * oTest.sizeof("int")), "int"), 10, "qsort elem 0")
		assertEq(oTest.ptrGet(oTest.offset(pArr, 4 * oTest.sizeof("int")), "int"), 50, "qsort elem 4")

	# ==================== Variadic Function Tests ====================

	func test_varfunc_sprintf
		pBuf = cffi_new("char", 128)
		pFmt = cffi_string("Int: %d, Double: %.2f")
		oFunc = cffi_varfunc(oFFI.library(), "sprintf", "int", ["ptr", "ptr"])
		assertIsPointer(oFunc, "cffi_varfunc should return pointer")

	# ==================== C Definition Parser Tests ====================

	func test_single_function
		n = cffi_cdef(oFFI.library(), "int abs(int);")
		assertEq(n, 1, "single function count")

	func test_multiple_functions
		n = cffi_cdef(oFFI.library(), "
			size_t strlen(const char*);
			int abs(int);
		")
		assertEq(n, 2, "multiple functions count")

	func test_function_void_param
		n = cffi_cdef(oFFI.library(), "int getpid(void);")
		assertEq(n, 1, "void param function count")

	func test_function_pointer_params
		n = cffi_cdef(oFFI.library(), "
			void* malloc(size_t);
			void free(void*);
		")
		assertEq(n, 2, "pointer params count")

	func test_function_multiple_params
		n = cffi_cdef(oFFI.library(), "int memcmp(const void*, const void*, size_t);")
		assertEq(n, 1, "multi-param function count")

	func test_function_const_char_star
		n = cffi_cdef(oFFI.library(), "int strcmp(const char*, const char*);")
		assertEq(n, 1, "const char* params count")

	func test_variadic_function
		n = cffi_cdef(oFFI.library(), "int printf(const char*, ...);")
		assertEq(n, 1, "variadic function count")

	func test_double_return_function
		n = cffi_cdef(oFFI.library(), "double atof(const char*);")
		assertEq(n, 1, "double return function count")

	func test_void_return_function
		n = cffi_cdef(oFFI.library(), "void exit(int);")
		assertEq(n, 1, "void return function count")

	func test_long_return_function
		n = cffi_cdef(oFFI.library(), "long strtol(const char*, char**, int);")
		assertEq(n, 1, "long return function count")

	func test_struct_simple
		n = cffi_cdef(oFFI.library(), "
			struct Point2D {
				int x;
				int y;
			};
		")
		assertEq(n, 1, "simple struct count")
		t = cffi_typeof("Point2D")
		assert(cffi_struct_size(t) > 0, "Point2D size > 0")

	func test_struct_mixed_types
		n = cffi_cdef(oFFI.library(), "
			struct MixedData {
				int i;
				double d;
				char c;
			};
		")
		assertEq(n, 1, "mixed struct count")

	func test_struct_pointer_field
		n = cffi_cdef(oFFI.library(), "
			struct StringWrapper {
				char* str;
				int length;
			};
		")
		assertEq(n, 1, "struct with pointer count")

	func test_struct_array_field
		n = cffi_cdef(oFFI.library(), "
			struct Buffer {
				char data[256];
				int size;
			};
		")
		assertEq(n, 1, "struct with array count")

	func test_struct_multiple
		n = cffi_cdef(oFFI.library(), "
			struct Vec2 {
				float x;
				float y;
			};
			struct Vec3 {
				float x;
				float y;
				float z;
			};
		")
		assertEq(n, 2, "multiple structs count")

	func test_struct_bitfield
		n = cffi_cdef(oFFI.library(), "
			struct BitField {
				unsigned int a : 4;
				unsigned int b : 8;
				int c;
			};
		")
		assertEq(n, 1, "struct with bitfield count")

	func test_struct_func_pointer_field
		n = cffi_cdef(oFFI.library(), "
			struct Operations {
				int (*add)(int, int);
				int (*sub)(int, int);
				int result;
			};
		")
		assertEq(n, 1, "struct with func ptr count")

	func test_union_simple
		n = cffi_cdef(oFFI.library(), "
			union Number {
				int i;
				float f;
				double d;
			};
		")
		assertEq(n, 1, "simple union count")

	func test_union_mixed
		n = cffi_cdef(oFFI.library(), "
			union DataValue {
				int i;
				char c;
				long l;
			};
		")
		assertEq(n, 1, "mixed union count")

	func test_union_multiple
		n = cffi_cdef(oFFI.library(), "
			union IntFloat {
				int i;
				float f;
			};
			union CharInt {
				char c;
				int i;
			};
		")
		assertEq(n, 2, "multiple unions count")

	func test_enum_explicit_values
		n = cffi_cdef(oFFI.library(), "
			enum Status {
				OK = 0,
				ERROR = 1,
				PENDING = 2
			};
		")
		assertEq(n, 1, "explicit enum count")
		t = cffi_typeof("Status")
		assertEq(cffi_enum_value(t, "OK"), 0, "Status::OK value")
		assertEq(cffi_enum_value(t, "ERROR"), 1, "Status::ERROR value")

	func test_enum_auto_increment
		n = cffi_cdef(oFFI.library(), "
			enum Direction {
				NORTH,
				EAST,
				SOUTH,
				WEST
			};
		")
		assertEq(n, 1, "auto enum count")
		t = cffi_typeof("Direction")
		assertEq(cffi_enum_value(t, "NORTH"), 0, "NORTH value")
		assertEq(cffi_enum_value(t, "EAST"), 1, "EAST value")
		assertEq(cffi_enum_value(t, "SOUTH"), 2, "SOUTH value")
		assertEq(cffi_enum_value(t, "WEST"), 3, "WEST value")

	func test_enum_mixed_auto_explicit
		n = cffi_cdef(oFFI.library(), "
			enum Priority {
				LOW = 1,
				MEDIUM,
				HIGH = 10,
				CRITICAL
			};
		")
		assertEq(n, 1, "mixed enum count")
		t = cffi_typeof("Priority")
		assertEq(cffi_enum_value(t, "LOW"), 1, "LOW value")
		assertEq(cffi_enum_value(t, "MEDIUM"), 2, "MEDIUM auto-increment")
		assertEq(cffi_enum_value(t, "HIGH"), 10, "HIGH value")
		assertEq(cffi_enum_value(t, "CRITICAL"), 11, "CRITICAL auto-increment")

	func test_typedef_simple
		n = cffi_cdef(oFFI.library(), "typedef unsigned long ulong;")
		assertEq(n, 1, "simple typedef count")

	func test_typedef_multiple
		n = cffi_cdef(oFFI.library(), "
			typedef int int32_alias;
			typedef double real;
		")
		assertEq(n, 2, "multiple typedefs count")

	func test_typedef_struct
		n = cffi_cdef(oFFI.library(), "
			typedef struct {
				int x;
				int y;
			} Point;
		")
		assertEq(n, 1, "typedef struct count")
		t = cffi_typeof("Point")
		assert(cffi_struct_size(t) > 0, "Point typedef size > 0")

	func test_typedef_union
		n = cffi_cdef(oFFI.library(), "
			typedef union {
				int i;
				float f;
			} Number;
		")
		assertEq(n, 1, "typedef union count")

	func test_typedef_enum
		n = cffi_cdef(oFFI.library(), "
			typedef enum {
				FALSE_VAL = 0,
				TRUE_VAL = 1
			} BoolAlias;
		")
		assertEq(n, 1, "typedef enum count")

	func test_typedef_func_pointer
		n = cffi_cdef(oFFI.library(), "typedef void (*callback)(int);")
		assertEq(n, 1, "function pointer typedef count")

	func test_typedef_array
		n = cffi_cdef(oFFI.library(), "typedef int matrix[16];")
		assertEq(n, 1, "array typedef count")

	func test_unsigned_types
		n = cffi_cdef(oFFI.library(), "
			unsigned int foo_func(unsigned int);
			unsigned char bar_func(unsigned char);
		")
		assertEq(n, 2, "unsigned types count")

	func test_signed_type
		n = cffi_cdef(oFFI.library(), "signed char test_signed_char(void);")
		assertEq(n, 1, "signed char count")

	func test_long_long
		n = cffi_cdef(oFFI.library(), "long long test_long_long(void);")
		assertEq(n, 1, "long long count")

	func test_long_double
		n = cffi_cdef(oFFI.library(), "long double test_long_double(void);")
		assertEq(n, 1, "long double count")

	func test_line_comment
		n = cffi_cdef(oFFI.library(), "
			// This is a comment
			int abs_comment(int);
		")
		assertEq(n, 1, "line comment handling")

	func test_block_comment
		n = cffi_cdef(oFFI.library(), "
			/* This is a block comment
			   spanning multiple lines */
			int abs_block(int);
		")
		assertEq(n, 1, "block comment handling")

	func test_null_lib_struct
		nullLib = cffi_nullptr()
		n = cffi_cdef(nullLib, "
			struct TestNull {
				int a;
				int b;
			};
		")
		assertEq(n, 1, "NULL lib struct count")

	func test_null_lib_functions
		nullLib = cffi_nullptr()
		n = cffi_cdef(nullLib, "
			int func1(int);
			double func2(double);
			void func3(void);
		")
		assertEq(n, 3, "NULL lib functions count")

	func test_mixed_struct_and_function
		n = cffi_cdef(oFFI.library(), "
			struct Config {
				int width;
				int height;
				char* title;
			};
			int setup(struct Config*);
		")
		assertEq(n, 2, "struct and function count")

	func test_mixed_enum_struct
		n = cffi_cdef(oFFI.library(), "
			enum Mode { MODE_A = 1, MODE_B = 2 };
			struct Settings {
				int mode;
				int value;
			};
		")
		assertEq(n, 2, "enum and struct count")

	func test_mixed_all_types
		n = cffi_cdef(oFFI.library(), "
			int mixed_func(int);
			struct MixedAll {
				int x;
				char* name;
			};
			union MixedAll {
				int i;
				float f;
			};
			enum MixedAllEnum { MA = 0, MB = 1 };
		")
		assertEq(n, 4, "all types mixed count")

	func test_extra_whitespace
		n = cffi_cdef(oFFI.library(), "  int    abs_ws   (  int  )  ;  ")
		assertEq(n, 1, "whitespace handling")

	func test_compact_declaration
		n = cffi_cdef(oFFI.library(), "int abs_compact(int);")
		assertEq(n, 1, "compact declaration")

	func test_deep_pointers
		n = cffi_cdef(oFFI.library(), "void do_magic(char*** ptr);")
		assertEq(n, 1, "triple pointer parsing")

	func test_opaque_pointer
		n = cffi_cdef(oFFI.library(), "
			struct OpaqueHandle;
			typedef struct OpaqueHandle* Handle;
		")
		assert(n = 1 OR n = 2, "opaque pointer typedef")

	func test_array_of_pointers
		n = cffi_cdef(oFFI.library(), "int main(int argc, char *argv[]);")
		assertEq(n, 1, "array of pointers")

	func test_nested_structs
		n = cffi_cdef(oFFI.library(), "
			struct Outer {
				struct Inner {
					int id;
				} in;
				int value;
			};
		")
		assertEq(n, 1, "nested struct parsing")

	func test_forward_declarations
		n = cffi_cdef(oFFI.library(), "
			struct Node;
			struct Node {
				struct Node* next;
				int data;
			};
		")
		assert(n >= 1, "forward declaration")

	func test_calling_conventions
		n = cffi_cdef(oFFI.library(), "
			extern void __stdcall Sleep(unsigned long dwMilliseconds);
			__declspec(dllexport) int do_something(void);
		")
		assertEq(n, 2, "ignore C-specific attributes")

	func test_anonymous_unions
		n = cffi_cdef(oFFI.library(), "
			struct Vector3 {
				union {
					struct { float x, y, z; };
					float v[3];
				};
			};
		")
		assertEq(n, 1, "anonymous union inside struct")

	# ==================== Error Handling Tests ====================

	func test_errno
		nErr = cffi_errno()
		assert(isNumber(nErr), "cffi_errno should return number")

	func test_strerror
		cMsg = cffi_strerror()
		assert(isString(cMsg), "cffi_strerror should return string")

	func test_error_typeof_unknown
		try
			cffi_typeof("NonexistentTypeXYZ123")
			raise("Should have failed for unknown type")
		catch
		done

	func test_error_null_ptr_get
		pNull = cffi_nullptr()
		try
			cffi_get(pNull, "int")
			raise("Should have failed on null pointer get")
		catch
		done

	func test_error_field_nonexistent
		oStruct = cffi_struct("ErrTest", [["x", "int"]])
		pS = cffi_struct_new(oStruct)
		try
			cffi_field(pS, oStruct, "nonexistent_xyz")
			raise("Should have failed for nonexistent field")
		catch
		done

	# ==================== OOP FFI Class Tests ====================

	func test_ffi_class_load
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		assert(oTest.library() != NULL, "FFI class should load library")

	func test_ffi_class_library
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		pLib = oTest.library()
		assert(isPointer(pLib), "library() should return pointer")

	func test_ffi_class_cFunc
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		oFunc = oTest.cFunc("strlen", "int", ["ptr"])
		assert(isPointer(oFunc), "cFunc should return function pointer")

	func test_ffi_class_funcPtr
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		pSym = oTest.sym("atoi")
		oFunc = oTest.funcPtr(pSym, "int", ["ptr"])
		assert(isPointer(oFunc), "funcPtr should return function pointer")

	func test_ffi_class_invoke
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		oFunc = oTest.cFunc("strlen", "int", ["ptr"])
		pStr = oTest.string("Hello invoke!")
		nLen = oTest.invoke(oFunc, [pStr])
		assertEq(nLen, 13, "invoke(strlen) should return correct length")

	func test_invoke_no_args
		if isWindows()
			# msvcrt.dll does not export _getpid on ARM64 Windows, so use
			# kernel32.dll's GetCurrentProcessId instead.
			oTest = new FFI("kernel32.dll")
			oFunc = oTest.cFunc("GetCurrentProcessId", "uint32", NULL)
		else
			oTest = new FFI(cLibcPath)
			oFunc = oTest.cFunc("getpid", "int", NULL)
		ok
		pid = oTest.invoke(oFunc, NULL)
		assert(pid > 0, "getpid via invoke with no args should return positive")

	func test_ffi_class_varFunc
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		oFunc = oTest.varFunc("sprintf", "int", ["ptr", "ptr"])
		assert(isPointer(oFunc), "varFunc should return function pointer")

	func test_ffi_class_varcall
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		pBuf = oTest.allocArray("char", 64)
		pFmt = oTest.string("Num: %d")
		oFunc = oTest.varFunc("sprintf", "int", ["ptr", "ptr"])
		assert(isPointer(oFunc), "varFunc should return variadic function pointer")
		oTest.varcall(oFunc, [pBuf, pFmt, 42])
		cResult = oTest.toString(pBuf)
		assertEq(cResult, "Num: 42", "varcall should format string")

	func test_ffi_class_alloc
		oTest = new FFI
		pInt = oTest.alloc("int")
		assert(isPointer(pInt), "alloc should return pointer")
		oTest.ptrSet(pInt, "int", 42)
		assertEq(oTest.ptrGet(pInt, "int"), 42, "alloc should work for single value")

	func test_ffi_class_allocArray
		oTest = new FFI
		pArr = oTest.allocArray("int", 3)
		assert(isPointer(pArr), "allocArray should return pointer")

	func test_ffi_class_sizeof
		oTest = new FFI
		assertEq(oTest.sizeof("int"), 4, "sizeof(int) should be 4")
		assertEq(oTest.sizeof("double"), 8, "sizeof(double) should be 8")

	func test_ffi_class_nullptr
		oTest = new FFI
		pNull = oTest.nullptr()
		assert(isNull(pNull), "nullptr should return NULL")

	func test_ffi_class_isNullPtr
		oTest = new FFI
		assert(oTest.isNullPtr(oTest.nullptr()), "isNullPtr(nullptr) should be true")
		pInt = oTest.alloc("int")
		assert(!oTest.isNullPtr(pInt), "isNullPtr(valid) should be false")

	func test_ffi_class_ptrGet
		oTest = new FFI
		pInt = oTest.alloc("int")
		oTest.ptrSet(pInt, "int", 12345)
		assertEq(oTest.ptrGet(pInt, "int"), 12345, "ptrGet should read value")

	func test_ffi_class_ptrSet
		oTest = new FFI
		pInt = oTest.alloc("int")
		oTest.ptrSet(pInt, "int", 99999)
		assertEq(oTest.ptrGet(pInt, "int"), 99999, "ptrSet should write value")

	func test_ffi_class_i64GetSet
		oTest = new FFI
		pI64 = oTest.alloc("int64")
		cValue = "1234567890123456789"
		oTest.i64Set(pI64, cValue, NULL, 0)
		cResult = oTest.i64Get(pI64, NULL, 0)
		assertEq(cResult, cValue, "i64Get/i64Set should work in FFI class")

		pU64 = oTest.alloc("uint64")
		cMax = "18446744073709551615"
		oTest.i64Set(pU64, cMax, NULL, 1)
		assertEq(oTest.i64Get(pU64, NULL, 1), cMax,
			"i64Get/i64Set unsigned max roundtrip should work in FFI class")

		pU64Arr = oTest.allocArray("uint64", 2)
		oTest.i64Set(pU64Arr, cMax, 0, 1)
		oTest.i64Set(pU64Arr, "9223372036854775808", 1, 1)
		assertEq(oTest.i64Get(pU64Arr, 0, 1), cMax, "unsigned indexed i64Get/i64Set element 0")
		assertEq(oTest.i64Get(pU64Arr, 1, 1), "9223372036854775808",
			"unsigned indexed i64Get/i64Set element 1")

	func test_ffi_class_deref
		oTest = new FFI
		pInt = oTest.alloc("int")
		oTest.ptrSet(pInt, "int", 777)
		pPtr = oTest.alloc("ptr")
		oTest.ptrSet(pPtr, "ptr", pInt)
		pDeref = oTest.deref(pPtr)
		assert(isPointer(pDeref), "deref without type should return pointer")

	func test_ffi_class_derefTyped
		oTest = new FFI
		pInt = oTest.alloc("int")
		oTest.ptrSet(pInt, "int", 555)
		pPtr = oTest.alloc("ptr")
		oTest.ptrSet(pPtr, "ptr", pInt)
		pDeref = oTest.derefTyped(pPtr, "ptr")
		assert(isPointer(pDeref), "derefTyped should return pointer")
		assertEq(oTest.ptrGet(pDeref, "int"), 555, "derefTyped should resolve correctly")

	func test_derefTyped
		pInt = cffi_new("int")
		cffi_set(pInt, "int", 555)
		pPtr = cffi_new("ptr")
		cffi_set(pPtr, "ptr", pInt)
		pDeref = oFFI.derefTyped(pPtr, "ptr")
		assert(isPointer(pDeref), "derefTyped should return pointer")
		assertEq(cffi_get(pDeref, "int"), 555, "derefTyped should resolve correctly")

	func test_ffi_class_offset
		oTest = new FFI
		pArr = oTest.allocArray("int", 3)
		pElem1 = oTest.offset(pArr, 0)
		pElem2 = oTest.offset(pArr, oTest.sizeof("int"))
		oTest.ptrSet(pElem1, "int", 100)
		oTest.ptrSet(pElem2, "int", 200)
		assertEq(oTest.ptrGet(pElem1, "int"), 100, "offset element 0")
		assertEq(oTest.ptrGet(pElem2, "int"), 200, "offset element 1")

	func test_ffi_class_string
		oTest = new FFI
		pStr = oTest.string("test string")
		assert(isPointer(pStr), "string() should return pointer")

	func test_ffi_class_toString
		oTest = new FFI
		pStr = oTest.string("Hello toString!")
		cResult = oTest.toString(pStr)
		assertEq(cResult, "Hello toString!", "toString should read C string")

	func test_ffi_class_sym
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		pSym = oTest.sym("strlen")
		assert(isPointer(pSym), "sym should return pointer")

	func test_ffi_class_struct
		oTest = new FFI
		oStruct = oTest.defineStruct("TestStruct", [["x", "int"], ["y", "int"]])
		assert(isPointer(oStruct), "defineStruct should return pointer")

	func test_ffi_class_structNew
		oTest = new FFI
		oStruct = oTest.defineStruct("Vec2", [["x", "int"], ["y", "double"]])
		pStruct = oTest.structNew(oStruct)
		assert(isPointer(pStruct), "structNew should return pointer")

	func test_ffi_class_fieldPtr
		oTest = new FFI
		oStruct = oTest.defineStruct("Point", [["x", "int"]])
		pStruct = oTest.structNew(oStruct)
		pX = oTest.fieldPtr(pStruct, oStruct, "x")
		assert(isPointer(pX), "fieldPtr should return pointer")
		oTest.ptrSet(pX, "int", 42)
		assertEq(oTest.ptrGet(pX, "int"), 42, "fieldPtr should allow read/write")

	func test_ffi_class_field
		oTest = new FFI
		oStruct = oTest.defineStruct("Point", [["x", "int"]])
		pStruct = oTest.structNew(oStruct)
		pX = oTest.field(pStruct, oStruct, "x")
		assert(isPointer(pX), "field should return pointer")

	func test_ffi_class_fieldOffset
		oTest = new FFI
		oStruct = oTest.defineStruct("AB", [["a", "char"], ["b", "int"]])
		nOffsetA = oTest.fieldOffset(oStruct, "a")
		nOffsetB = oTest.fieldOffset(oStruct, "b")
		assertEq(nOffsetA, 0, "First field offset should be 0")
		assert(nOffsetB > 0, "Second field offset should be > 0")

	func test_ffi_class_structSize
		oTest = new FFI
		oStruct = oTest.defineStruct("Triple", [["a", "int"], ["b", "int"], ["c", "int"]])
		nSize = oTest.structSize(oStruct)
		assert(nSize >= 12, "Struct of 3 ints should be at least 12 bytes")

	func test_ffi_class_union
		oTest = new FFI
		oUnion = oTest.defineUnion("Number", [["i", "int"], ["d", "double"]])
		assert(isPointer(oUnion), "defineUnion should return pointer")

	func test_ffi_class_unionNew
		oTest = new FFI
		oUnion = oTest.defineUnion("Data", [["i", "int"], ["d", "double"]])
		pUnion = oTest.unionNew(oUnion)
		assert(isPointer(pUnion), "unionNew should return pointer")

	func test_ffi_class_unionSize
		oTest = new FFI
		oUnion = oTest.defineUnion("Mixed", [["i", "int"], ["d", "double"], ["c", "char"]])
		nSize = oTest.unionSize(oUnion)
		assert(nSize >= 8, "Union with double should be at least 8 bytes")

	func test_ffi_class_enum
		oTest = new FFI
		oEnum = oTest.enum("Status", [
			["OK", 0],
			["ERROR", 1],
			["WARN", 2]
		])
		assert(isPointer(oEnum), "enum should return pointer")

	func test_ffi_class_enumValue
		oTest = new FFI
		oEnum = oTest.enum("Color", [
			["RED", 0],
			["GREEN", 1],
			["BLUE", 2]
		])
		assertEq(oTest.enumValue(oEnum, "RED"), 0, "First enum value should be 0")
		assertEq(oTest.enumValue(oEnum, "GREEN"), 1, "Second enum value should be 1")
		assertEq(oTest.enumValue(oEnum, "BLUE"), 2, "Third enum value should be 2")

	func test_ffi_class_callback
		oTest = new FFI
		oCb = oTest.callback("test_callback_handler2", "int", ["int", "int"])
		assert(isPointer(oCb), "callback should return pointer")

	func test_ffi_class_cdef
		oTest = new FFI
		oTest.loadLib(cLibcPath)
		nParsed = oTest.cdef("struct TestCDef { int x; int y; };")
		assert(nParsed >= 0, "cdef should parse without error")

	func test_ffi_class_errno
		oTest = new FFI
		nErr = oTest.errno()
		assert(isNumber(nErr), "errno should return number")

	func test_ffi_class_strerror
		oTest = new FFI
		cMsg = oTest.strError()
		assert(isString(cMsg), "strError should return string")

	# ==================== sizeof Tests ====================

	func test_sizeof_int
		nSize = cffi_sizeof("int")
		assert(nSize = 4, "sizeof(int) should be 4")

	func test_sizeof_double
		nSize = cffi_sizeof("double")
		assert(nSize = 8, "sizeof(double) should be 8")

	func test_sizeof_pointer
		nSize = cffi_sizeof("ptr")
		arch = getarch()
		is64 = ((arch = "x64") or (arch = "arm64"))
		if is64
			assert(nSize = 8, "sizeof(ptr) should be 8 on 64-bit")
		else
			assert(nSize = 4, "sizeof(ptr) should be 4 on 32-bit")
		ok

	func test_sizeof_char
		nSize = cffi_sizeof("char")
		assert(nSize = 1, "sizeof(char) should be 1")

	func test_sizeof_long
		nSize = cffi_sizeof("long")
		if isWindows()
			# On Windows, long is ALWAYS 4 bytes (LLP64)
			assertEq(nSize, 4, "sizeof(long) should be 4 on Windows")
		else
			# On Linux/macOS, long is 8 bytes on 64-bit (LP64)
			arch = getarch()
			is64 = ((arch = "x64") or (arch = "arm64"))
			if is64
				assertEq(nSize, 8, "sizeof(long) should be 8 on 64-bit Unix")
			else
				assertEq(nSize, 4, "sizeof(long) should be 4 on 32-bit Unix")
			ok
		ok

	# ==================== Dynamic Binding Tests ====================

	func test_cffi_bind_single
		pLib = cffi_load(cLibcPath)
		cffi_bind(pLib, "abs", "int", ["int"])
		assertEq(abs(-42), 42, "cffi_bind() should register native abs()")

	func test_cffi_bind_batch
		pLib = cffi_load(cLibcPath)
		cffi_cdef(pLib, "long labs(long); int atoi(const char*);")
		nCount = cffi_bind()
		assert(nCount >= 2, "cffi_bind() with no args should register all cdef functions")
		assertEq(labs(-123456), 123456, "cffi_bind() batch should register native labs()")
		assertEq(atoi(cffi_string("777")), 777, "cffi_bind() batch should register native atoi()")

	func test_bind_method
		oTest = new FFI(cLibcPath)
		oTest.bind("atoi", "int", ["ptr"])
		pStr = oTest.string("999")
		nResult = oTest.atoi(pStr)
		assertEq(nResult, 999, "bind() should create method for atoi")

	func test_bind_native
		oTest = new FFI(cLibcPath)
		oTest.bindNative("labs", "long", ["long"])
		nResult = labs(-123456)
		assertEq(nResult, 123456, "bindNative() should register native labs()")

	func test_bind_all
		oTest = new FFI(cLibcPath)
		oTest.cdef("int abs(int); long labs(long); int atoi(const char*);")
		nCount = oTest.bindAll()
		assert(nCount >= 2, "bindAll() should register at least 2 functions")
		assertEq(abs(-99), 99, "bindAll() should register native abs()")

	func test_bind_2param
		oTest = new FFI(cLibcPath)
		oTest.cdef("int strcmp(const char*, const char*);")
		oTest.bindAll()
		assertEq(strcmp("abc", "abc"), 0, "cdef+bindAll 2-param: strcmp same")
		assert(strcmp("abc", "def") < 0, "cdef+bindAll 2-param: strcmp diff")

	func test_bind_3param
		oTest = new FFI(cLibcPath)
		oTest.cdef("void* memset(void*, int, unsigned long);")
		oTest.bindAll()
		pBuf = oTest.allocArray("char", 16)
		memset(pBuf, 0x41, 8)
		assertEq(oTest.toString(pBuf), "AAAAAAAA", "cdef+bindAll 3-param: memset")

	func test_bind_double_ret
		oTest = new FFI(cLibcPath)
		oTest.cdef("double atof(const char*);")
		oTest.bindAll()
		nVal = atof("3.14")
		assert(nVal > 3.13 and nVal < 3.15, "cdef+bindAll double return: atof")

	func test_bind_variadic_bindAll
		oTest = new FFI(cLibcPath)
		oTest.cdef("int printf(const char*, ...);")
		nCount = oTest.bindAll()
		assert(nCount >= 1, "variadic cdef+bindAll should register at least 1")

	func test_bind_variadic_call_int
		oTest = new FFI(cLibcPath)
		oTest.cdef("int printf(const char*, ...);")
		oTest.bindAll()
		nRet = printf("int: %d" + char(10), 42)
		assert(nRet >= 0, "variadic call with int arg should return >= 0")

	func test_bind_variadic_call_str
		oTest = new FFI(cLibcPath)
		oTest.cdef("int printf(const char*, ...);")
		oTest.bindAll()
		nRet = printf("str: %s" + char(10), "Ring")
		assert(nRet >= 0, "variadic call with string arg should return >= 0")

	func test_bind_variadic_call_double
		oTest = new FFI(cLibcPath)
		oTest.cdef("int printf(const char*, ...);")
		oTest.bindAll()
		nRet = printf("pi=%.2f" + char(10), 3.14)
		assert(nRet >= 0, "variadic call with double arg should return >= 0")

	func test_bind_variadic_snprintf
		oTest = new FFI(cLibcPath)
		if isWindows()
			oTest.cdef("int _snprintf(char*, unsigned long, const char*, ...);")
			oTest.bindAll()
			pBuf = oTest.allocArray("char", 64)
			_snprintf(pBuf, 64, "%s=%d", "x", 42)
			assertEq(oTest.toString(pBuf), "x=42", "variadic _snprintf via cdef+bindAll")
		else
			oTest.cdef("int snprintf(char*, unsigned long, const char*, ...);")
			oTest.bindAll()
			pBuf = oTest.allocArray("char", 64)
			snprintf(pBuf, 64, "%s=%d", "x", 42)
			assertEq(oTest.toString(pBuf), "x=42", "variadic snprintf via cdef+bindAll")
		ok

	func test_bind_variadic_mixed_batch
		oTest = new FFI(cLibcPath)
		if isWindows()
			oTest.cdef("
				int abs(int);
				int strcmp(const char*, const char*);
				int printf(const char*, ...);
				int _snprintf(char*, unsigned long, const char*, ...);
			")
			nCount = oTest.bindAll()
			assert(nCount >= 4, "mixed variadic+non-variadic bindAll should register >= 4")
			assertEq(abs(-7), 7, "mixed batch: abs")
			assertEq(strcmp("x", "x"), 0, "mixed batch: strcmp")
			nRet = printf("ok: %d" + char(10), 1)
			assert(nRet >= 0, "mixed batch: printf")
			pBuf = oTest.allocArray("char", 32)
			_snprintf(pBuf, 32, "val=%d", 99)
			assertEq(oTest.toString(pBuf), "val=99", "mixed batch: _snprintf")
		else
			oTest.cdef("
				int abs(int);
				int strcmp(const char*, const char*);
				int printf(const char*, ...);
				int snprintf(char*, unsigned long, const char*, ...);
			")
			nCount = oTest.bindAll()
			assert(nCount >= 4, "mixed variadic+non-variadic bindAll should register >= 4")
			assertEq(abs(-7), 7, "mixed batch: abs")
			assertEq(strcmp("x", "x"), 0, "mixed batch: strcmp")
			nRet = printf("ok: %d" + char(10), 1)
			assert(nRet >= 0, "mixed batch: printf")
			pBuf = oTest.allocArray("char", 32)
			snprintf(pBuf, 32, "val=%d", 99)
			assertEq(oTest.toString(pBuf), "val=99", "mixed batch: snprintf")
		ok

	# ==================== ABI Selection Tests ====================

	func test_abi_default_explicit
		oTest = new FFI(cLibcPath)
		oFunc = cffi_func(oTest.library(), "strlen", "int", ["ptr"], "default")
		pStr = cffi_string("Hello ABI")
		nLen = cffi_invoke(oFunc, pStr)
		assertEq(nLen, 9, "strlen with explicit default abi")
		if isLinux() and getarch() = "x64"
			oFunc2 = cffi_func(oTest.library(), "strlen", "int", ["ptr"], "unix64")
			assertEq(cffi_invoke(oFunc2, pStr), 9, "strlen with unix64 abi")
		ok

	func test_abi_invalid
		oTest = new FFI(cLibcPath)
		nRaised = 0
		try
			oFunc = cffi_func(oTest.library(), "strlen", "int", ["ptr"], "not_an_abi")
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "invalid abi name raises")
		if getarch() = "x64"
			nRaised = 0
			try
				oFunc = cffi_func(oTest.library(), "strlen", "int", ["ptr"], "stdcall")
			catch
				nRaised = 1
			done
			assertEq(nRaised, 1, "stdcall is rejected on 64-bit")
		ok

	func test_abi_set_abi
		oTest = new FFI(cLibcPath)
		oTest.setAbi("default")
		oStrlen = oTest.cFunc("strlen", "int", ["ptr"])
		pStr = oTest.string("setAbi")
		assertEq(oTest.invoke(oStrlen, [pStr]), 6, "setAbi default works")
		oTest.setAbi(NULL)
		oAbs = oTest.cFunc("abs", "int", ["int"])
		assertEq(oTest.invoke(oAbs, [-7]), 7, "setAbi NULL falls back to platform default")

	# ==================== C99 Complex Type Tests ====================

	func test_complex_sizeof
		try
			nSz = cffi_sizeof("_Complex double")
		catch
			return  # complex unsupported on this platform
		done
		assertEq(nSz, 16, "_Complex double size")
		assertEq(cffi_sizeof("_Complex float"), 8, "_Complex float size")
		assertEq(cffi_sizeof("_Complex long double"), 2 * cffi_sizeof("long double"),
			"_Complex long double size")

	func test_complex_byval_arg
		cLibmPath = detectLibm()
		if isNull(cLibmPath)
			return
		ok
		pLibm = cffi_load(cLibmPath)
		if cffi_isnull(cffi_sym(pLibm, "cabs"))
			return
		ok
		oCabs = cffi_func(pLibm, "cabs", "double", ["_Complex double"])
		nRes = cffi_invoke(oCabs, [[3.0, 4.0]])
		assert(nRes > 4.99 and nRes < 5.01, "cabs(3+4i) via [re, im] list = 5")
		# complex by value from a blob pointer
		pZ = cffi_new("_Complex double")
		cffi_set(cffi_offset(pZ, 0), "double", 0.0)
		cffi_set(cffi_offset(pZ, 8), "double", 1.0)
		nRes2 = cffi_invoke(oCabs, [pZ])
		assert(nRes2 > 0.99 and nRes2 < 1.01, "cabs(i) via blob pointer = 1")

	func test_complex_byval_return
		cLibmPath = detectLibm()
		if isNull(cLibmPath)
			return
		ok
		pLibm = cffi_load(cLibmPath)
		if cffi_isnull(cffi_sym(pLibm, "csqrt"))
			return
		ok
		oCsqrt = cffi_func(pLibm, "csqrt", "_Complex double", ["_Complex double"])
		aRes = cffi_invoke(oCsqrt, [[-1.0, 0.0]])
		assert(isList(aRes) and len(aRes) >= 2, "csqrt returns a [re, im] list")
		assert(aRes[1] > -0.01 and aRes[1] < 0.01, "csqrt(-1) re = 0, got " + aRes[1])
		assert(aRes[2] > 0.99 and aRes[2] < 1.01, "csqrt(-1) im = 1, got " + aRes[2])
		aRes2 = cffi_invoke(oCsqrt, [[3.0, 4.0]])
		assert(aRes2[1] > 1.99 and aRes2[1] < 2.01, "csqrt(3+4i) re = 2")
		assert(aRes2[2] > 0.99 and aRes2[2] < 1.01, "csqrt(3+4i) im = 1")

	func test_complex_cb z
		return [10, 20]

	func test_complex_callback_create
		try
			oCb = cffi_callback("test_complex_cb", "_Complex double", ["_Complex double"])
		catch
			return  # complex unsupported on this platform
		done
		assertIsPointer(oCb, "complex callback creation with complex arg/return")

	func test_complex_cstruct_field
		try
			nC = cffi_sizeof("_Complex double")
			oTest = new FFI(cLibcPath)
			oTest.cdef("struct ComplexPair { _Complex double z; int tag; };")
			t = cffi_typeof("ComplexPair")
			nSz = cffi_struct_size(t)
		catch
			return  # complex unsupported on this platform
		done
		assertEq(nSz, 24, "ComplexPair size: 16-byte complex + int, align 8")
		pS = cffi_struct_new(t)
		pZ = cffi_field(pS, t, "z")
		cffi_set(cffi_offset(pZ, 0), "double", 1.5)
		cffi_set(cffi_offset(pZ, 8), "double", 2.5)
		assertEq(cffi_get(cffi_offset(pZ, 0), "double"), 1.5, "complex field re")
		assertEq(cffi_get(cffi_offset(pZ, 8), "double"), 2.5, "complex field im")

	# ==================== 128-bit Integer Tests ====================

	func test_int128_sizeof
		try
			nSz = cffi_sizeof("int128")
		catch
			return  # int128 unsupported on this platform
		done
		assertEq(nSz, 16, "int128 size")
		assertEq(cffi_sizeof("uint128"), 16, "uint128 size")

	func test_int128_set_get
		try
			p = cffi_new("int128")
		catch
			return  # int128 unsupported on this platform
		done
		try
			cffi_set_i128(p, "1", NULL, 0)
		catch
			return  # int128 value conversion needs compiler 128-bit support (missing on MSVC)
		done
		cffi_set_i128(p, "170141183460469231731687303715884105727", NULL, 0)
		assertEq(cffi_get_i128(p, NULL, 0), "170141183460469231731687303715884105727",
			"int128 max roundtrip")
		cffi_set_i128(p, "-170141183460469231731687303715884105728", NULL, 0)
		assertEq(cffi_get_i128(p, NULL, 0), "-170141183460469231731687303715884105728",
			"int128 min roundtrip")
		cffi_set_i128(p, "340282366920938463463374607431768211455", NULL, 1)
		assertEq(cffi_get_i128(p, NULL, 1), "340282366920938463463374607431768211455",
			"uint128 max roundtrip")
		# array indexing
		pArr = cffi_new("int128", 2)
		cffi_set_i128(pArr, "123456789012345678901234567890", 0, 0)
		cffi_set_i128(pArr, "-987654321098765432109876543210", 1, 0)
		assertEq(cffi_get_i128(pArr, 0, 0), "123456789012345678901234567890", "int128 array idx 0")
		assertEq(cffi_get_i128(pArr, 1, 0), "-987654321098765432109876543210", "int128 array idx 1")
		# overflow must be rejected
		nRaised = 0
		try
			cffi_set_i128(p, "170141183460469231731687303715884105728", NULL, 0)
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "int128 overflow rejected")

	func test_int128_divide
		try
			cffi_sizeof("int128")
		catch
			return  # int128 unsupported on this platform
		done
		# __divti3 is exported by libgcc_s on GNU toolchains
		try
			pGcc = cffi_load("libgcc_s.so.1")
		catch
			return
		done
		if cffi_isnull(cffi_sym(pGcc, "__divti3"))
			return
		ok
		oDiv = cffi_func(pGcc, "__divti3", "int128", ["int128", "int128"])
		cQ = cffi_invoke(oDiv, ["170141183460469231731687303715884105727", "2"])
		assertEq(cQ, "85070591730234615865843651857942052863",
			"__divti3((2^127-1), 2)")
		cQ2 = cffi_invoke(oDiv, ["-170141183460469231731687303715884105728", "7"])
		assertEq(cQ2, "-24305883351495604533098186245126300818",
			"__divti3(INT128_MIN, 7)")

	# ==================== Long Double Precision Tests ====================

	func test_long_double_bridge
		p = cffi_new("long double")
		cffi_set_ld(p, "3.14159265358979323846264338327950288")
		c1 = cffi_get_ld(p)
		assert(c1 != "", "ldGet returns a value")
		assertEq(c1, cffi_get_ld(p), "ldGet stable across reads")
		# On platforms where long double == double (e.g. MSVC x64) the string
		# path cannot keep more digits than the number path, so the
		# beyond-double-precision assertion cannot hold there.
		if cffi_sizeof("long double") <= 8
			return
		ok
		# String bridging must keep more precision than a double can hold:
		# the same digits pushed through a Ring number lose precision at
		# digit ~17, while the string path keeps ~21 significant digits.
		cffi_set_ld(p, "1.23456789012345678901234567890")
		cStr = cffi_get_ld(p)
		cffi_set(p, "long double", 1.23456789012345678901234567890)
		cNum = cffi_get_ld(p)
		assert(cStr != cNum, "string set keeps digits beyond double precision: " + cStr + " vs " + cNum)
		# printf-style decimal roundtrip: set from the formatted string again
		cffi_set_ld(p, cStr)
		assertEq(cffi_get_ld(p), cStr, "ldSet(ldGet) roundtrip is stable")

	func test_long_double_string_arg
		cLibmPath = detectLibm()
		if isNull(cLibmPath)
			return
		ok
		pLibm = cffi_load(cLibmPath)
		if cffi_isnull(cffi_sym(pLibm, "fmodl"))
			return
		ok
		oFmodl = cffi_func(pLibm, "fmodl", "long double", ["long double", "long double"])
		# 1e400 only fits a long double wider than double (x87 80-bit or IEEE
		# quad); on double-sized long double platforms (MSVC, Apple Silicon)
		# strtold overflows to inf and fmodl(inf, 7) is nan.
		if cffi_sizeof("long double") > 8
			nRes = cffi_invoke(oFmodl, ["1e400", "7"])
			assert(nRes >= 0 and nRes < 7, "fmodl(1e400, 7) in [0,7): string carries extended-precision value, got " + nRes)
		ok
		nRes2 = cffi_invoke(oFmodl, [5.5, 2])
		assertEq(nRes2, 1.5, "fmodl(5.5, 2) number args")

	# ==================== Reusable Call Plan Test ====================

	func test_call_plan_loop
		oTest = new FFI(cLibcPath)
		oStrlen = oTest.cFunc("strlen", "int", ["ptr"])
		pStr = oTest.string("plan-loop")
		for i = 1 to 200
			n = oTest.invoke(oStrlen, [pStr])
			if n != 9
				raise("call plan loop mismatch at iteration " + i)
			ok
		next
		assert(true, "200 invokes through the reusable call plan")

	# ==================== Regression Fix Tests ====================

	func test_cdef_struct_inline_array_layout
		oTest = new FFI(cLibcPath)
		n = oTest.cdef("
			struct InlineArrBuf {
				char data[256];
				int size;
			};
			struct Mat2x3 {
				int m[2][3];
				int tag;
			};
		")
		assertEq(n, 2, "inline array structs parsed")
		tBuf = cffi_typeof("InlineArrBuf")
		assertEq(cffi_struct_size(tBuf), 260, "InlineArrBuf size must include 256-byte array")
		assertEq(cffi_field_offset(tBuf, "data"), 0, "InlineArrBuf.data offset")
		assertEq(cffi_field_offset(tBuf, "size"), 256, "InlineArrBuf.size offset")
		tMat = cffi_typeof("Mat2x3")
		assertEq(cffi_struct_size(tMat), 28, "Mat2x3 size must include 2x3 ints")
		assertEq(cffi_field_offset(tMat, "tag"), 24, "Mat2x3.tag offset")

	func test_cdef_bitfield_signed_and_zerowidth
		oTest = new FFI(cLibcPath)
		oTest.cdef("
			struct SignedFlags {
				int a : 3;
				unsigned int b : 5;
				unsigned int : 4;
				unsigned int : 0;
				int c;
			};
		")
		t = cffi_typeof("SignedFlags")
		assertEq(cffi_struct_size(t), 8, "SignedFlags size with zero-width bitfield")
		assertEq(cffi_field_offset(t, "a"), 0, "SignedFlags.a offset")
		assertEq(cffi_field_offset(t, "b"), 0, "SignedFlags.b offset")
		assertEq(cffi_field_offset(t, "c"), 4, "SignedFlags.c aligned after :0")
		p = cffi_struct_new(t)
		pA = cffi_field(p, t, "a")
		pB = cffi_field(p, t, "b")
		pC = cffi_field(p, t, "c")
		cffi_set(pA, "int", -1)
		assertEq(cffi_get(pA, "int"), -1, "signed 3-bit bitfield preserves -1")
		cffi_set(pA, "int", -4)
		assertEq(cffi_get(pA, "int"), -4, "signed 3-bit bitfield preserves -4")
		cffi_set(pA, "int", 3)
		assertEq(cffi_get(pA, "int"), 3, "signed 3-bit bitfield preserves 3")
		cffi_set(pB, "int", 31)
		assertEq(cffi_get(pB, "int"), 31, "unsigned 5-bit bitfield stays unsigned")
		cffi_set(pC, "int", 1234)
		for i = 1 to 200
			cffi_set(pB, "int", i % 32)
			assertEq(cffi_get(pB, "int"), i % 32, "bitfield loop readback")
		next
		assertEq(cffi_get(pC, "int"), 1234, "normal field intact after bitfield loop")

	func test_cdef_typedef_alias_and_qualifiers
		oTest = new FFI(cLibcPath)
		oTest.cdef("
			typedef unsigned int my_u32;
			typedef struct TagPoint {
				int x;
				int y;
			} AliasPoint;
		")
		assertEq(cffi_sizeof("my_u32"), 4, "typedef scalar size")
		assertEq(cffi_sizeof("my_u32*"), cffi_sizeof("ptr"), "typedef pointer size")
		assertEq(cffi_sizeof("const my_u32"), 4, "const typedef size")
		assertEq(cffi_sizeof("char * const"), cffi_sizeof("ptr"), "char * const size")
		assertEq(cffi_sizeof("const char * restrict"), cffi_sizeof("ptr"), "const char * restrict size")
		assertEq(cffi_sizeof("AliasPoint"), 8, "typedef struct alias size")
		assertEq(cffi_sizeof("AliasPoint*"), cffi_sizeof("ptr"), "typedef struct alias pointer size")
		assertEq(cffi_sizeof("struct TagPoint"), 8, "struct-prefixed sizeof")
		tAlias = cffi_typeof("AliasPoint")
		assertEq(cffi_struct_size(tAlias), 8, "typeof typedef struct alias size")
		assertEq(cffi_field_offset(tAlias, "y"), 4, "typeof typedef struct alias field offset")

	func test_cdef_enum_type_and_hex
		oTest = new FFI(cLibcPath)
		oTest.cdef("
			enum HexEnum {
				H_NEG = -5,
				H_HEX = 0x20,
				H_AFTER
			};
		")
		assertEq(cffi_sizeof("HexEnum"), cffi_sizeof("int"), "sizeof enum by name")
		assertEq(cffi_sizeof("enum HexEnum"), cffi_sizeof("int"), "sizeof enum with keyword")
		t = cffi_typeof("HexEnum")
		assertEq(cffi_enum_value(t, "H_NEG"), -5, "negative enum value")
		assertEq(cffi_enum_value(t, "H_HEX"), 32, "hex enum value")
		assertEq(cffi_enum_value(t, "H_AFTER"), 33, "enum auto-increment after hex")

	func test_cdef_union_layout_and_typeof
		oTest = new FFI(cLibcPath)
		oTest.cdef("union CdefU { int i; double d; };")
		t = cffi_typeof("CdefU")
		assertEq(cffi_union_size(t), 8, "cdef union size")
		assertEq(cffi_field_offset(t, "d"), 0, "cdef union field offset")
		assertEq(cffi_sizeof("union CdefU"), 8, "sizeof union with keyword")

	func test_cdef_pending_abi_reset
		oTest = new FFI(cLibcPath)
		n = oTest.cdef("
			extern void __stdcall NonExistentWinSym(int);
			int abs(int);
		")
		assertEq(n, 2, "unresolved stdcall + resolved abs parsed")
		oTest.bindAll()
		assertEq(abs(-19), 19, "abs still callable after unresolved stdcall")

	func test_cdef_many_params_and_paren_name
		pNull = cffi_nullptr()
		cParams = ""
		for i = 1 to 70
			if i > 1
				cParams += ", "
			ok
			cParams += "int p" + i
		next
		nMany = cffi_cdef(pNull, "int huge_fn(" + cParams + ");")
		assertEq(nMany, 1, "function with 70 params parses cleanly")
		nParen = cffi_cdef(pNull, "int (paren_decl)(int x);")
		assertEq(nParen, 1, "parenthesized function name parses cleanly")
		nBad = cffi_cdef(pNull, "int bad_fn(NoSuchType123 x);")
		assertEq(nBad, 0, "function with unknown param type is rejected")

	func test_bind_all_idempotent
		oTest = new FFI(cLibcPath)
		oTest.cdef("int abs(int);")
		nFirst = oTest.bindAll()
		nSecond = oTest.bindAll()
		assert(nFirst >= 1, "first bindAll registers newly declared function")
		assertEq(nSecond, 0, "second bindAll does not duplicate already-bound trampolines")

	func test_i64_unsigned_and_validation
		pU = cffi_new("uint64", 2)
		cMax = "18446744073709551615"
		cffi_set_i64(pU, cMax, 0, 1)
		assertEq(cffi_get_i64(pU, 0, 1), cMax, "uint64 max roundtrip via cffi_set/get_i64")
		cffi_set_i64(pU, "9223372036854775808", 1, 1)
		assertEq(cffi_get_i64(pU, 1, 1), "9223372036854775808", "uint64 array index 1")
		cffi_set(pU, "uint64", cMax)
		assertEq(cffi_get(pU, "uint64"), cMax, "uint64 max via cffi_set/get")

		aBad = [
			["18446744073709551616", 1],
			["-1", 1],
			["123abc", 0],
			["9223372036854775808", 0]
		]
		for aCase in aBad
			nRaised = 0
			try
				cffi_set_i64(pU, aCase[1], 0, aCase[2])
			catch
				nRaised = 1
			done
			assertEq(nRaised, 1, "cffi_set_i64 rejects " + aCase[1])
		next

		nRaised = 0
		try
			cffi_set(pU, "int64", "123xyz")
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_set rejects invalid int64 string")

	func test_cb_str nVal
		if nVal = 1
			return "cb-hello"
		ok
		return "cb-other"

	func test_cb_ld
		return "3.14159265358979323846"

	func test_cb_maybe_void nReturnVal
		if nReturnVal = 1
			return 42
		ok

	func test_callback_invoke_direct
		oCbAdd = cffi_callback("test_callback_handler2", "int", ["int", "int"])
		oAddFn = cffi_funcptr(oCbAdd, "int", ["int", "int"])
		assertEq(cffi_invoke(oAddFn, [13, 29]), 42, "direct invoke of int callback")

		oCbStr = cffi_callback("test_cb_str", "string", ["int"])
		oStrFn = cffi_funcptr(oCbStr, "string", ["int"])
		assertEq(cffi_invoke(oStrFn, [1]), "cb-hello", "direct invoke of string-returning callback")

		oCbLd = cffi_callback("test_cb_ld", "long double", [])
		oLdFn = cffi_funcptr(oCbLd, "long double", [])
		nLd = cffi_invoke(oLdFn)
		assert(nLd > 3.14 and nLd < 3.15, "long double callback return from string")

	func test_callback_no_stale_return
		oCb = cffi_callback("test_cb_maybe_void", "int", ["int"])
		oFn = cffi_funcptr(oCb, "int", ["int"])
		assertEq(cffi_invoke(oFn, [1]), 42, "callback first call returns 42")
		assertEq(cffi_invoke(oFn, [0]), 0, "callback second call returning nothing gives 0, not stale 42")

	func test_callback_long_signature
		aArgs = []
		for i = 1 to 150
			add(aArgs, "int")
		next
		oCb = cffi_callback("test_callback_handler", "void", aArgs)
		assertIsPointer(oCb, "callback with 150 params allocates call_buf cleanly")

	func test_callback_string_return_reuses_buffer
		oCb = cffi_callback("test_cb_str", "string", ["int"])
		oFn = cffi_funcptr(oCb, "char*", ["int"])
		pFirst = cffi_invoke(oFn, [1])
		assertEq(cffi_tostring(pFirst), "cb-hello", "callback string return first value")
		pSecond = cffi_invoke(oFn, [2])
		assertEq(cffi_tostring(pSecond), "cb-other", "callback string return second value")
		assert(pFirst = pSecond, "callback string returns reuse one bounded buffer")

	func test_set_callback_in_struct
		oDef = cffi_struct("CbHolder", [["fn", "ptr"]])
		pHolder = cffi_struct_new(oDef)
		oCb = cffi_callback("test_callback_handler2", "int", ["int", "int"])
		pField = cffi_field(pHolder, oDef, "fn")
		cffi_set(pField, "ptr", oCb)
		pFnPtr = cffi_get(pField, "ptr")
		oFn = cffi_funcptr(pFnPtr, "int", ["int", "int"])
		assertEq(cffi_invoke(oFn, [17, 25]), 42, "callback stored in struct field is unwrapped")

	func test_set_pointer_invalid_raises
		pPtr = cffi_new("ptr")
		nRaised = 0
		try
			cffi_set(pPtr, "ptr", 42)
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_set rejects non-zero number for ptr")
		nRaised = 0
		try
			cffi_set(pPtr, "ptr", [1, 2])
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_set rejects plain list for ptr")

	func test_set_pointer_string_reuses_buffer
		pPtr = cffi_new("ptr")
		cffi_set(pPtr, "ptr", "alpha")
		pFirst = cffi_get(pPtr, "ptr")
		assertEq(cffi_tostring(pFirst), "alpha", "pointer slot initial string value")
		cffi_set(pPtr, "ptr", "bravo")
		pSecond = cffi_get(pPtr, "ptr")
		assertEq(cffi_tostring(pSecond), "bravo", "pointer slot overwritten string value")
		assert(pFirst = pSecond, "pointer slot overwrite reuses one bounded buffer")

		pOther = cffi_new("ptr")
		cffi_set(pOther, "ptr", "other")
		pOtherVal = cffi_get(pOther, "ptr")
		assert(!(pOtherVal = pSecond), "distinct pointer slots keep separate buffers")
		assertEq(cffi_tostring(pOtherVal), "other", "second pointer slot value intact")
		assertEq(cffi_tostring(pSecond), "bravo", "first pointer slot value intact")

		oDef = cffi_struct("StrPtrHolder", [["name", "ptr"]])
		pHolder = cffi_struct_new(oDef)
		pField = cffi_field(pHolder, oDef, "name")
		cffi_set(pField, "ptr", "one")
		pFieldFirst = cffi_get(pField, "ptr")
		cffi_set(pField, "ptr", "two")
		pFieldSecond = cffi_get(pField, "ptr")
		assertEq(cffi_tostring(pFieldSecond), "two", "struct pointer field overwrite value")
		assert(pFieldFirst = pFieldSecond, "struct pointer field overwrite reuses buffer")

		cLong = ""
		for i = 1 to 300
			cLong += "x"
		next
		cffi_set(pPtr, "ptr", cLong)
		assertEq(cffi_tostring(cffi_get(pPtr, "ptr")), cLong, "pointer slot handles longer string")
		cffi_set(pPtr, "ptr", "tail")
		assertEq(cffi_tostring(cffi_get(pPtr, "ptr")), "tail", "pointer slot handles shorter string")
		assertEq(cffi_tostring(cffi_get(pOther, "ptr")), "other",
			"growing one slot does not disturb another")

	func test_invoke_plain_list_for_ptr_raises
		oStrlen = cffi_func(oFFI.library(), "strlen", "int", ["ptr"])
		nRaised = 0
		try
			cffi_invoke(oStrlen, [[1, 2, 3]])
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_invoke rejects plain list for pointer parameter")

	func test_cdef_unknown_field_type_rejected
		pNull = cffi_nullptr()
		n = cffi_cdef(pNull, "
			struct HasUnknownField {
				NoSuchFieldType123 bogus;
				int y;
			};
		")
		assertEq(n, 0, "struct with unknown field type is rejected")
		nRaised = 0
		try
			cffi_typeof("HasUnknownField")
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "struct with unknown field type is not registered")

		nTypedef = cffi_cdef(pNull, "
			typedef struct {
				NoSuchFieldType123 bogus;
				int y;
			} BadTypedefStruct;
		")
		assertEq(nTypedef, 0, "typedef struct with unknown field type is rejected")
		nRaised = 0
		try
			cffi_typeof("BadTypedefStruct")
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "typedef struct with unknown field type is not registered")

		nUnion = cffi_cdef(pNull, "
			union HasUnknownUnionField {
				NoSuchFieldType123 bogus;
				int y;
			};
		")
		assertEq(nUnion, 0, "union with unknown field type is rejected")
		nRaised = 0
		try
			cffi_typeof("HasUnknownUnionField")
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "union with unknown field type is not registered")

	func test_struct_invalid_field_raises
		nRaised = 0
		try
			cffi_struct("BadStruct", [["x", "NoSuchTypeXYZ"]])
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_struct rejects unknown field type")
		nRaised = 0
		try
			cffi_union("BadUnion", [["x", "NoSuchTypeXYZ"]])
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_union rejects unknown field type")

	func test_wstring_utf8_roundtrip
		# UTF-8 bytes for "café 中文 😀" — avoids locale dependence on Unix
		cUtf8 = "caf" + char(0xC3) + char(0xA9) + " " +
			char(0xE4) + char(0xB8) + char(0xAD) +
			char(0xE6) + char(0x96) + char(0x87) + " " +
			char(0xF0) + char(0x9F) + char(0x98) + char(0x80)
		pW = cffi_wstring(cUtf8)
		assertEq(cffi_wtostring(pW), cUtf8, "UTF-8 wstring roundtrip preserves multibyte & astral chars")

	func test_deref_int128_and_null_tostring
		pNull = cffi_nullptr()
		assertEq(cffi_tostring(pNull), "", "cffi_tostring(NULL) returns empty string")
		assertEq(cffi_wtostring(pNull), "", "cffi_wtostring(NULL) returns empty string")

		oS = cffi_struct("DerefAgg", [["x", "int"]])
		pS = cffi_struct_new(oS)
		nRaised = 0
		try
			cffi_deref(pS, "DerefAgg")
		catch
			nRaised = 1
		done
		assertEq(nRaised, 1, "cffi_deref rejects aggregate type")

		try
			p128 = cffi_new("int128")
			cffi_set_i128(p128, "-170141183460469231731687303715884105728", NULL, 0)
		catch
			return  # int128 unsupported on this platform
		done
		assertEq(cffi_deref(p128, "int128"), "-170141183460469231731687303715884105728",
			"cffi_deref reads exact int128")

	func test_complex_callback_invoke
		try
			oCb = cffi_callback("test_complex_cb", "_Complex double", ["_Complex double"])
		catch
			return  # complex unsupported on this platform
		done
		oFn = cffi_funcptr(oCb, "_Complex double", ["_Complex double"])
		aRes = cffi_invoke(oFn, [[1.0, 2.0]])
		assert(isList(aRes) and len(aRes) >= 2, "complex callback returns [re, im]")
		assertEq(aRes[1], 10, "complex callback re")
		assertEq(aRes[2], 20, "complex callback im")

	func test_temp_string_and_struct_return_loop
		oTest = new FFI(cLibcPath)
		oStrlen = oTest.cFunc("strlen", "int", ["ptr"])
		for i = 1 to 500
			assertEq(oTest.invoke(oStrlen, ["loop-temp-str"]), 13, "temp string strlen loop")
		next
		oDivDef = cffi_struct("div_t_loop", [["quot", "int"], ["rem", "int"]])
		oDiv = oTest.cFunc("div", "div_t_loop", ["int", "int"])
		for i = 1 to 500
			pRes = oTest.invoke(oDiv, [17, 5])
			assertEq(cffi_get(cffi_field(pRes, oDivDef, "quot"), "int"), 3, "div quot loop")
			assertEq(cffi_get(cffi_field(pRes, oDivDef, "rem"), "int"), 2, "div rem loop")
		next

	func test_interior_pointer_return_survives_temp_string
		oTest = new FFI(cLibcPath)
		oStrchr = oTest.cFunc("strchr", "char*", ["ptr", "int"])
		pChr = oTest.invoke(oStrchr, ["abcdef", 100])
		assertIsPointer(pChr, "strchr returns a pointer")
		assertEq(oTest.toString(pChr), "def", "strchr pointer into temp string stays valid")
		oStrstr = oTest.cFunc("strstr", "char*", ["ptr", "ptr"])
		pStr = oTest.invoke(oStrstr, ["hello world", "world"])
		assertIsPointer(pStr, "strstr returns a pointer")
		assertEq(oTest.toString(pStr), "world", "strstr pointer into temp string stays valid")

	func test_cdef_union_inline_array_layout
		oTest = new FFI(cLibcPath)
		n = oTest.cdef("union InlineArrUnion { char data[16]; int i; };")
		assertEq(n, 1, "inline array union parsed")
		t = cffi_typeof("InlineArrUnion")
		assertEq(cffi_union_size(t), 16, "union with char[16] must be 16 bytes")
		assertEq(cffi_field_offset(t, "data"), 0, "InlineArrUnion.data offset")
		assertEq(cffi_field_offset(t, "i"), 0, "InlineArrUnion.i offset")

	func test_highlevel_inline_array_fields
		tBuf = cffi_struct("HLInlineArrBuf", [
			["data", "char[16]"],
			["size", "int"]
		])
		assertEq(cffi_struct_size(tBuf), 20, "high-level struct char[16] size")
		assertEq(cffi_field_offset(tBuf, "data"), 0, "high-level array field offset")
		assertEq(cffi_field_offset(tBuf, "size"), 16, "field after high-level array offset")
		pBuf = cffi_struct_new(tBuf)
		pData = cffi_field(pBuf, tBuf, "data")
		for i = 0 to 15
			cffi_set(cffi_offset(pData, i), "char", 65 + i)
		next
		pSize = cffi_field(pBuf, tBuf, "size")
		cffi_set(pSize, "int", 1234)
		for i = 0 to 15
			assertEq(cffi_get(cffi_offset(pData, i), "char"), 65 + i, "struct array elements intact")
		next
		assertEq(cffi_get(pSize, "int"), 1234, "field after struct array intact")

		tMat = cffi_struct("HLInlineMat", [
			["m", "int[2][3]"],
			["tag", "int"]
		])
		assertEq(cffi_struct_size(tMat), 28, "high-level multi-dim array size")
		assertEq(cffi_field_offset(tMat, "tag"), 24, "tag after multi-dim array offset")

		tSpaced = cffi_struct("HLInlineSpaced", [
			["m", "int [2] [3]"],
			["tag", "int"]
		])
		assertEq(cffi_struct_size(tSpaced), 28, "spaced array syntax size")
		assertEq(cffi_field_offset(tSpaced, "tag"), 24, "spaced array syntax offset")

		tPtrArr = cffi_struct("HLPtrArr", [
			["items", "char*[4]"],
			["count", "int"]
		])
		nPtrSize = cffi_sizeof("ptr")
		assertEq(cffi_field_offset(tPtrArr, "count"), 4 * nPtrSize, "pointer array field offset")
		assert(cffi_struct_size(tPtrArr) >= 4 * nPtrSize + cffi_sizeof("int"),
			"pointer array contributes to struct size")

		tUnion = cffi_union("HLInlineArrUnion", [
			["data", "char[16]"],
			["i", "int"]
		])
		assertEq(cffi_union_size(tUnion), 16, "high-level union char[16] size")
		assertEq(cffi_field_offset(tUnion, "data"), 0, "high-level union array offset")
		assertEq(cffi_field_offset(tUnion, "i"), 0, "high-level union scalar offset")
		pUnion = cffi_union_new(tUnion)
		pUData = cffi_field(pUnion, tUnion, "data")
		for i = 0 to 15
			cffi_set(cffi_offset(pUData, i), "char", 97 + i)
		next
		for i = 0 to 15
			assertEq(cffi_get(cffi_offset(pUData, i), "char"), 97 + i, "union array elements intact")
		next
		pUI = cffi_field(pUnion, tUnion, "i")
		cffi_set(pUI, "int", 0x41424344)
		assertEq(cffi_get(pUI, "int"), 0x41424344, "union scalar field intact")

		tUMat = cffi_union("HLInlineArrUnionMat", [
			["m", "int[2][3]"],
			["d", "double"]
		])
		assertEq(cffi_union_size(tUMat), 24, "high-level union multi-dim array size")

	func test_variadic_double_promotion
		oTest = new FFI(cLibcPath)
		if isWindows()
			oTest.cdef("int _snprintf(char*, unsigned long, const char*, ...);")
			oTest.bindAll()
			pBuf = oTest.allocArray("char", 64)
			_snprintf(pBuf, 64, "%.2f", 3.0)
			assertEq(oTest.toString(pBuf), "3.00", "whole double stays double for %f")
			_snprintf(pBuf, 64, "%d", 3.0)
			assertEq(oTest.toString(pBuf), "3", "whole double still promotes to int for %d")
		else
			oTest.cdef("int snprintf(char*, unsigned long, const char*, ...);")
			oTest.bindAll()
			pBuf = oTest.allocArray("char", 64)
			snprintf(pBuf, 64, "%.2f", 3.0)
			assertEq(oTest.toString(pBuf), "3.00", "whole double stays double for %f")
			snprintf(pBuf, 64, "%d", 3.0)
			assertEq(oTest.toString(pBuf), "3", "whole double still promotes to int for %d")
			snprintf(pBuf, 64, "%*.*f", 8, 2, 3.0)
			assertEq(oTest.toString(pBuf), "    3.00", "star width/precision with double")
		ok
