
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
#ifndef KLANG_HASH_TABLE_H
#define KLANG_HASH_TABLE_H

#include "klang_compiler_types.h"

/*
==================================================================
handle to a hash table to be passed around 
==================================================================
*/
typedef void k_hash_handle_t;

/*
==================================================================
creates a hash table with x number of entries
@entries:
return: hash table handle
==================================================================
*/
extern k_hash_handle_t *k_hash_create(const u16 entries);

/*
==================================================================
push a value into the hash, if possible. if the value already exists
in the table, this function returns false
@entries:
return: true when value is new and added. false if value already exists
==================================================================
*/
extern boolean k_hash_push(const k_hash_handle_t *hash, k_token_string_t value);

/*
==================================================================
get a value_t out of a hash table, by its name. can return NULL
@hash: table
@name: of value
return: value if found. NULL if not found
==================================================================
*/
extern const k_value_t *k_hash_get_value(const k_hash_handle_t *hash, k_token_string_t name);

/*
==================================================================
update an existsing value with new_value. these values _must_ be of
the same type. trying to set a variable of a different type will fail
@hash: table
@source_name: of the value stored in the table
@new_value: to set to the stored value in the table
return: true if the value was able to be updated (and is of the same type of new_value)
==================================================================
*/
extern boolean k_hash_update_value(const k_hash_handle_t *hash, k_token_string_t source_name, k_value_t *new_value);

#endif // KLANG_HASH_TABLE_H

