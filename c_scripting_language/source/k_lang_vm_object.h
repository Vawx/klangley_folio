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

#if !defined(_K_LANG_VM_OBJECT_H_)
#define _K_LANG_VM_OBJECT_H_

#include "k_lang_int.h"
#include "k_lang_compiler_types.h"
#include "k_lang_lexical_types.h"

/*
==================================================================
creates a new instance of a script object, of type
@type: type ot create
return: new instance of a script object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_create(K_LANG_SCRIPT_OBJECT_TYPE type);

/*
==================================================================
init an already created script object as bound function
@src_obj: an already created script object, of a bound function type
@reciever: value recieving the return of this function
@closure_object: scoped closure object 
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_bound_function(k_lang_script_object_t *src_obj, k_lang_value_t *reciever, k_lang_script_object_t *closure_obj);

/*
==================================================================
init an already created script object as a closure
@src_obj: an already created script object, of a closure type
@function_object: initialized function object to associate with the closure
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_closure(k_lang_script_object_t *src_obj, k_lang_script_object_t *function_object);

/*
==================================================================
init an already created script object as a function
@src_obj: an already created script object, of a function type
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_function(k_lang_script_object_t *src_obj);

/*
==================================================================
init an already created script object as a _native_ function
@src_obj: an already created script object, of a _native_ function type
@function_object: function to call
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_native_function(k_lang_script_object_t *src_obj, k_lang_script_object_t *function_object);

/*
==================================================================
init an already created script object as a _const_ string
@src_obj: an already created script object, of a _const_ string type
@str: ptr to the string
@len: length of the string
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_string_const(k_lang_script_object_t *src_obj, const char *str, const u32 len);

/*
==================================================================
init an already created script object as a string
@src_obj: an already created script object, of a string type
@str: ptr to the string
@len: length of the string
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_string(k_lang_script_object_t *src_obj, char *str, u32 len);

/*
==================================================================
init an already created script object as a string, allocated and filled as a copy
@src_obj: an already created script object, of a string type
@str: ptr to the string
@len: length of the string
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_string_copy(k_lang_script_object_t *src_obj, char *str, u32 len);

/*
==================================================================
init an already created script object as a up value (scoped function value)
@src_object: already created script object, as a up value
@val: the value to create from
return: updated src_object
==================================================================
*/
extern k_lang_script_object_t *k_lang_script_object_init_up_value(k_lang_script_object_t *src_obj, k_lang_value_t *val);


#endif

