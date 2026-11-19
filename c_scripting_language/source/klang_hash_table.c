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

#include "klang_array.h"
#include "klang_lexical_types.h"
#include "klang_compiler_types.h"
#include "klang_int_types.h"

/*
==================================================================
a container that holds an array and the number of entries
with entries and a hash, the mod is the index in the array
@table: array
@entries: number of entries in array
==================================================================
*/
typedef struct k_hash_t {
	k_lang_array_handle_t *table;
	u32 entries;
} k_hash_t;

/*
==================================================================
how many tables are allocated 
==================================================================
*/
#define K_HASH_TABLES_MAX_TABLES 32

/*
==================================================================
container for hash tables
@tables: the tables
==================================================================
*/
typedef struct k_hash_tables_t {
	k_lang_array_handle_t *tables;
} k_hash_tables_t;

/*
==================================================================
static global hash_tables
==================================================================
*/
static k_hash_tables_t hash_tables;

/*
==================================================================
holds hash tables that can be created
return: void
==================================================================
*/
static void k_hash_tables_init() {
	if(hash_tables.tables == NULL) {
		hash_tables.tables = k_lang_array_create(K_HASH_TABLES_MAX_TABLES, sizeof(k_hash_t));
	}
}

/*
==================================================================
creates a hash table with x number of entries
@entries:
return: hash table handle
==================================================================
*/
k_hash_t *k_hash_create(const u16 entries) {
	k_hash_tables_init();
	k_hash_t *next = k_lang_array_next(hash_tables.tables);
	next->entries = entries;
	next->table = k_lang_array_create(entries, sizeof(k_ident_value_t));
	k_lang_array_commit(hash_tables.tables, next);
	k_lang_array_seek_end(next->table);
	return next;
}

/*
==================================================================
push a value into the hash, if possible. if the value already exists
in the table, this function returns false
@entries:
return: true when value is new and added. false if value already exists
==================================================================
*/
boolean k_hash_push(const k_hash_t *hash, k_token_string_t lexeme) {
	const u16 mod = lexeme.hash % hash->entries;
	k_ident_value_t *entry = k_lang_array_at(hash->table, mod);
	if(entry->value.type == K_TOKEN_VALUE_TYPE_NONE) {
		memcpy(&entry->ident.ptr, lexeme.ptr, lexeme.len);
		u8 *len = &entry->ident.len;
		*len = lexeme.len;
		u64 *hash = &entry->ident.hash;
		return k_true;
	}

	return k_false; // already in table
}

/*
==================================================================
get a value_t out of a hash table, by its name. can return NULL
@hash: table
@name: of value
return: value if found. NULL if not found
==================================================================
*/
const k_value_t *k_hash_get_value(const k_hash_t *hash, k_token_string_t name) {
	const u16 mod = name.hash % hash->entries;
	k_ident_value_t *entry = k_lang_array_at(hash->table, mod);
	return &entry->value;
}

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
boolean k_hash_update_value(const k_hash_t *hash, k_token_string_t source_name, k_value_t *new_value) {
	const u16 mod = source_name.hash % hash->entries;
	k_ident_value_t *entry = k_lang_array_at(hash->table, mod);
	if(entry->value.type == K_TOKEN_VALUE_TYPE_NONE) {
		memcpy(&entry->value, new_value, sizeof(k_value_t));
		return k_true;
	}
	return k_false;
}