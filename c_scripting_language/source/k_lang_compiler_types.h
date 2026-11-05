/*
====================================================================================================================================
written in 2026 by kyle langley as a portfolio piece, exploring language design, interpreters, and compilers

Copyright <2026> <KYLE LANGLEY>
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files 
(the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, 
publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, 
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, 
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. 
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, 
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE 
USE OR OTHER DEALINGS IN THE SOFTWARE.
====================================================================================================================================
*/

#if !defined(_K_LANG_COMPILER_TYPES_H_)
#define _K_LANG_COMPILER_TYPES_H_

#include "k_lang_lexical_types.h"

/*
==================================================================
fwd declare
==================================================================
*/
typedef struct k_lang_code_blob_t k_lang_code_blob_t;
typedef struct k_lang_script_object_t k_lang_script_object_t;

/*
==================================================================
compiler object value type
==================================================================
*/
typedef enum K_LANG_VALUE_TYPE {
	K_LANG_VALUE_TYPE_NONE,
	K_LANG_VALUE_TYPE_FLOAT,
	K_LANG_VALUE_TYPE_INT,
	K_LANG_VALUE_TYPE_VARIABLE,
	K_LANG_VALUE_TYPE_STRING,
	K_LANG_VALUE_TYPE_ARR,
	K_LANG_VALUE_TYPE_BOOLEAN,
	K_LANG_VALUE_TYPE_NULL,
	K_LANG_VALUE_TYPE_OBJ,
	K_LANG_VALUE_TYPE_CLOSURE,
	K_LANG_VALUE_TYPE_INDENTIFIER,
} K_LANG_VALUE_TYPE;

/*
==================================================================
compiler value string type
union:
@ptr: ptr to the string
@character: single character type
@len: string len
==================================================================
*/
typedef struct k_lang_value_string_t {
	union {
		const char *ptr;
		char character;
	};
	u32 len;
} k_lang_value_string_t;

/*
==================================================================
struct representing a compiler value. post lexing/parsing
@type: type of value
union:
@r_val: real value (64 bit floating point)
@i_val: integer value (64 bit signed integer)
@s_val: string value
@a_val: array ptr
@name: name of the value, if needed
==================================================================
*/
typedef struct k_lang_value_t {
	K_LANG_VALUE_TYPE type;
	union {
		r64 r_val;
		s64 i_val;
		boolean b_val;
		k_lang_value_string_t s_val;
		k_lang_script_object_t *script_obj;
		void *a_val;
	};
	k_lang_value_string_t name;
} k_lang_value_t;

/*
==================================================================
struct representing types of script objects
==================================================================
*/
typedef enum K_LANG_SCRIPT_OBJECT_TYPE {
	K_LANG_SCRIPT_OBJECT_TYPE_NONE,
	K_LANG_SCRIPT_OBJECT_BOUND_METHOD,
	K_LANG_SCRIPT_OBJECT_TYPE_CLOSURE,
	K_LANG_SCRIPT_OBJECT_TYPE_BOUND_FUNCTION,
	K_LANG_SCRIPT_OBJECT_TYPE_FUNCTION,
	K_LANG_SCRIPT_OBJECT_TYPE_NATIVE_FUNCTION,
	K_LANG_SCRIPT_OBJECT_TYPE_STRING_CONST,
	K_LANG_SCRIPT_OBJECT_TYPE_STRING,
	K_LANG_SCRIPT_OBJECT_TYPE_INSTANCE,
	K_LANG_SCRIPT_OBJECT_TYPE_UP_VALUE,
} K_LANG_SCRIPT_OBJECT_TYPE;

/*
==================================================================
struct representing a script object for a function
@argument_count: number of arguments/parameters in function
@up_value_count: how many up value values
@blob: code blob for this function
@lexeme: the function lexeme (holds name)
==================================================================
*/
typedef struct k_lang_script_object_function_t {
	u8 argument_count;
	u8 up_value_count;
	const k_lang_code_blob_t *blob;
	const k_lang_token_lexeme_t *lexeme;
} k_lang_script_object_function_t;

/*
==================================================================
native function pointer for native functions called by script
@arg_count: number of value arguments
@args: value ptr, length of arg_count
return: k_lang_value_t template
==================================================================
*/
typedef k_lang_value_t(*k_lang_script_native_function)(u8 arg_count, k_lang_value_t *args);

/*
==================================================================
struct representing a native function
@arg_count: argument count
@args: pointer to values,length of arg_count
@func_ptr: native function pointer
==================================================================
*/
typedef struct k_lang_script_object_native_function_t {
	const u8 arg_count;
	const k_lang_value_t *args;
	k_lang_script_native_function func_ptr;
} k_lang_script_object_native_function_t;

/*
==================================================================
struct representing a string object
@is_const: is this string constant or not
union:
struct:
@len: length of the string
@ptr: pointer to the string.
struct:
@len_const: const length of the string
@ptr_const: const ptr to the string
==================================================================
*/
typedef struct k_lang_script_object_string_t {
	boolean is_const;
	union {
		struct {
			u32 len;
			char *ptr;
		};
		struct {
			const u32 len_const;
			const char *ptr_const;
		};
	};	
} k_lang_script_object_string_t;

/*
==================================================================
struct representing a scoped value reference
@value_ref: reference to the value this up_value is referencing
@abandend: if the local variable has been popped off the stack, 
this is filled in place
@next: next up value in the list
@prev: last up value in the list
==================================================================
*/
typedef struct k_lang_script_object_up_value_t k_lang_script_object_up_value_t;
struct k_lang_script_object_up_value_t {
	const k_lang_value_t *value_ref;
	k_lang_value_t abandend;
	k_lang_script_object_up_value_t *next;
	k_lang_script_object_up_value_t *prev;
}; 

/*
==================================================================
struct representing an object closure. a closure is a way to keep
the outer scope for a function that has been defined inside of a 
scope. this allows the function to keep the values where it 
was created;
@func_ptr: to call
@up_values: scope resolved values the function has access to
@up_value_count: number of up values (scope accessible values)
==================================================================
*/
typedef struct k_lang_script_object_closure_t {
	k_lang_script_object_function_t *func_ptr;
	k_lang_array_handle_t **up_values; // k_lang_script_object_up_value_t
} k_lang_script_object_closure_t;

/*
==================================================================
struct representing a variable bound function. example: var x = add(40, 23)
@reciver: the value that recieves the value of the return from the
bound function its associated to.
@up_values: array of up values (scoped values) the function has
has access to.
@up_value_count: number of up galues.
==================================================================
*/
typedef struct k_lang_script_object_bound_function_t {
	k_lang_value_t *reciever;
	k_lang_script_object_closure_t *closure;
} k_lang_script_object_bound_function_t;

/*
==================================================================
struct representing a script object
@type: type of script object
@next: next object in the link list
@previous: previous object in the link list
union:
@string: string object
@closure: function and its available scoped values
@function: script function call
@bound_function: variable bound function
@native_function: native function call from script
==================================================================
*/
struct k_lang_script_object_t {
	K_LANG_SCRIPT_OBJECT_TYPE type;
	const k_lang_script_object_t *next;
	const k_lang_script_object_t *previous;

	union {
		k_lang_script_object_string_t string;
		k_lang_script_object_closure_t closure;
		k_lang_script_object_function_t function;
		k_lang_script_object_bound_function_t bound_function;
		k_lang_script_object_native_function_t native_function;
		k_lang_script_object_up_value_t up_value;
	};
};

/*
==================================================================
struct representing a blob of byte instruction and program constants
@instructions: byte code instructions for the code blob
@constants: constant value(s) in the program(s)
==================================================================
*/
struct k_lang_code_blob_t {
	k_lang_array_handle_t *instructions;	// u8 byte code instructions
	k_lang_array_handle_t *constants;		// k_lang_value_t
};

/*
==================================================================
enum for compiler operator type precedence
==================================================================
*/
typedef enum K_LANG_COMPILER_PRECEDENCE {
	K_LANG_COMPILER_PRECEDENCE_NONE,
	K_LANG_COMPILER_PRECEDENCE_ASSIGNMENT,	// =
	K_LANG_COMPILER_PRECEDENCE_OR,			// or (||)
	K_LANG_COMPILER_PRECEDENCE_AND,         // and (&&)
	K_LANG_COMPILER_PRECEDENCE_EQUALITY,    // == or !=
	K_LANG_COMPILER_PRECEDENCE_COMPARISON,  // > or < or >= or <=
	K_LANG_COMPILER_PRECEDENCE_TERM,		// + or -
	K_LANG_COMPILER_PRECEDENCE_FACTOR,		// * or /
	K_LANG_COMPILER_PRECEDENCE_UNARY,		// ! or -, as left side (!valid) or (-100)
	K_LANG_COMPILER_PRECEDENCE_CALL,		// . or () or [] - member or func
	K_LANG_COMPILER_PRECEDENCE_PRIMARY,
} K_LANG_COMPILER_PRECEDENCE;

#endif

