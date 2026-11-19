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

#include "klang_platform_flags.h"
#include "klang_lexical_types.h"
#include "klang_array.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

/*
=======================================================================================
max number of entries a single tokenizer can have
=======================================================================================
*/
#define K_TOKEN_MAX_ENTRIES_TO_TOKENIZER kilobytes(10)

/*
=======================================================================================
struct that describtes a keyword and token type pair
@key_word: string representation known as a keyword
@type: type of token that is of this keyword
=======================================================================================
*/
typedef struct k_token_keyword_pair_t {
    const char *key_word;
    const K_TOKEN_TYPE type;
    const K_TOKEN_VALUE_TYPE value_type;
} k_token_keyword_pair_t;

/*
=======================================================================================
internal utility array that pairs token types to keyword strings.
used for filtering chunks of a-z text.
=======================================================================================
*/
static k_token_keyword_pair_t k_keywords[] = {
    {K_LANG_KEYWORD_NUMBER, K_TOKEN_TYPE_IDENT, K_TOKEN_VALUE_TYPE_NUMBER},
    {K_LANG_KEYWORD_VOID, K_TOKEN_TYPE_VOID, K_TOKEN_VALUE_TYPE_VOID},
    {K_LANG_KEYWORD_FOR, K_TOKEN_TYPE_FOR, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_IF, K_TOKEN_TYPE_IF, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_ELSE, K_TOKEN_TYPE_ELSE, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_ELSE_IF, K_TOKEN_TYPE_ELSE_IF, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_RETURN, K_TOKEN_TYPE_RETURN, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_IMPLEMENT, K_TOKEN_TYPE_IMPLEMENT, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_TRUE, K_TOKEN_TYPE_TRUE, K_TOKEN_VALUE_TYPE_BOOLEAN},
    {K_LANG_KEYWORD_FALSE, K_TOKEN_TYPE_FALSE, K_TOKEN_VALUE_TYPE_BOOLEAN},
    {K_LANG_KEYWORD_PRINT, K_TOKEN_TYPE_PRINT, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_FUNC, K_TOKEN_TYPE_FUNC, K_TOKEN_VALUE_TYPE_STRING},
    {K_LANG_KEYWORD_NULL, K_TOKEN_TYPE_NULL, K_TOKEN_VALUE_TYPE_NULL},
};

/*
=======================================================================================
struct that describes the memory space of a source code file
@start: ptr where the code starts
@walking: wherever the code "is at" now
@end: ptr to the last character of the source code
=======================================================================================
*/
typedef struct k_tokenizer_dynamic_source_t {
    char *start;
    char *walking;
    char *end;
} k_tokenizer_dynamic_source_t;

/*
=======================================================================================
struct describing a tokenizer, which takes plain text source code and 
converts it into an array of tokens
@src: source code ptr
@len: len of src code
@dynamic_source: this is the "active" memory the lexer uses to create tokens
@tokens: list of tokens generated from src
=======================================================================================
*/
typedef struct k_tokenizer_t {
    const char *src;
    const u16 len;
    k_tokenizer_dynamic_source_t dynamic_source;
    k_lang_array_handle_t *tokens;
    k_token_t *token_start;
    k_token_t *token_walking;
    k_token_t *token_end;
} k_tokenizer_t;

/*
=======================================================================================
internal max amount of tokenizers in the tokenizer list object
=======================================================================================
*/
#define K_LANG_TOKENIZER_LIST_LENGTH 255

/*
=======================================================================================
struct describing a list of tokenizers
@handles: array handles to tokenizer objects
=======================================================================================
*/
typedef struct k_tokenizer_list_t {
    k_lang_array_handle_t *handles;
} k_tokenizer_list_t;

/*
=======================================================================================
internal array which holds handles to tokenizers
=======================================================================================
*/
static k_tokenizer_list_t tokenizer_list;

/*
=======================================================================================
internal utility to check a character against number characters
@c: character to check
return: true if number (0-9) character. false if not
=======================================================================================
*/
static boolean k_lexical_internal_is_digit(const char c) {
	if(c >= '0' && c <= '9') {
		return k_true;
	}
	return k_false;
}

/*
=======================================================================================
internal utility to check a character against upper case characters
@c: character to check
return: true if upper case character. false if not
=======================================================================================
*/
static boolean k_lexical_internal_is_upper_case_character(const char c) {
	return (c >= 'A' && c <= 'Z') ? k_true : k_false;
}

/*
=======================================================================================
internal utility to check a character against lower case characters
@c: character to check
return: true if lower case character. false if not
=======================================================================================
*/
static boolean k_lexical_internal_is_lower_case_character(const char c) {
	return (c >= 'a' && c <= 'z') ? k_true : k_false;
}

/*
=======================================================================================
internal utility to check a character against keywords or symbol characters
@c: character to check
return: true if symbol character. false if not
=======================================================================================
*/
static boolean k_lexical_internal_is_keyword_or_symbol_letter(char c) {
	return (k_lexical_internal_is_upper_case_character(c) || k_lexical_internal_is_lower_case_character(c)) || c == '_';
}

/*
=======================================================================================
internal utility to check a character against terminator characters
@c: character to check
return: true if terminator character. false if not
=======================================================================================
*/
static boolean k_lexical_internal_is_character_terminator(char c) {
	return c == '\n' || c == '\r' || c == '\t' || c == '\v';
}

/*
 =======================================================================================
internal utility to link prev<->current<->next tokens in a linked-list
@token: current token generated
@last_token: last token generated
return: update last token 
=======================================================================================
*/
static k_token_t *k_lexical_internal_link_tokens(k_token_t *token, k_token_t *last_token) {
	if(last_token == NULL) {
		last_token = token;
	} else {
		token->last = last_token;
		last_token->next = token;
		last_token = token;
	}
	return last_token;
}

/*
=======================================================================================
internal utility function to take a string and convert it to a floating point number
@str: the string to convert
@len: len of thge strinb
return: 64 bit floating point representation of the str text
=======================================================================================
*/
static r64 k_lexical_string_to_float(const char *str, u32 len) {
    r64 result = 0.0000000f;
    r64 factor = 1.0000000f;
    if(*str == '-') {
        ++str;
        factor = -1.000000f;
    };

    char buffer[32] = {0};
    memcpy(buffer, str, len);

    char *seen_ptr = NULL;
    const char *buffer_ptr = &buffer[0];

    for(s64 point_seen = 0; *buffer_ptr; ++buffer_ptr) {

        if(*buffer_ptr == '.') {
            point_seen = 1;
            seen_ptr = buffer_ptr;
            continue;
        };
        s64 rem = *buffer_ptr - '0';
        if(rem >= 0 && rem <= 9) {
            if(point_seen) factor /= 10.000000f;
            result = result * 10.000000f + rem;
        };
    };

    r64 actual_result = result * factor;

    u32 pow_amount = 4;
    if(buffer_ptr > seen_ptr) {
        pow_amount = buffer_ptr - seen_ptr;
    }

    r64 f = pow(10, pow_amount);
    result = trunc(actual_result * f) / f;	
    return result;
};

/*
=======================================================================================
internal function that advances the tokenizer dynamic array by 1
@tokenizer: to update
return: the new 'walking' character
=======================================================================================
*/
static unsigned char k_lexical_internal_advance_tokenizer(k_tokenizer_t *tokenizer) {
    if(tokenizer != NULL && tokenizer->dynamic_source.walking + 1 <= tokenizer->dynamic_source.end) {
        unsigned char next = *tokenizer->dynamic_source.walking;
        ++tokenizer->dynamic_source.walking;
        return next;
    }
    return -1;
}

/*
=======================================================================================
internal function that advances the tokenizer dynamic array by count
@tokenizer: to alter
@count: number of bytes to move the tokenizer dynamic array source
return: the new 'walking' character
=======================================================================================
*/
static unsigned char k_lexical_internal_advance_tokenizer_by(k_tokenizer_t *tokenizer, const s8 count) {
    if(tokenizer != NULL && (tokenizer->dynamic_source.walking + count <= tokenizer->dynamic_source.end && tokenizer->dynamic_source.walking + count >= tokenizer->dynamic_source.start)) {
        tokenizer->dynamic_source.walking += count;
        return *tokenizer->dynamic_source.walking;
    }
    return -1;
}

/*
=======================================================================================
internal function that looks at the n'th token, relative to the current state of the
tokenizer list.
@tokenizer: to alter
@count: number forward from walking to get char
return: the offset 'walking' character
=======================================================================================
*/
static const unsigned char k_lexical_internal_peek_tokenizer_by(k_tokenizer_t *tokenizer, const s8 count) {
    if(tokenizer != NULL && tokenizer->dynamic_source.walking + count <= tokenizer->dynamic_source.end) {
        const unsigned char t = *(tokenizer->dynamic_source.walking + count);
        return t;
    }
    return -1;
}

/*
 =======================================================================================
internal function to generate an operation token from the current section of 
code in tokenizer.
@token_next: the next token that will be generated
@tokenizer: parent tokenize object. holds source code and tokens
return: updated token_next
=======================================================================================
*/
static k_token_t *k_lexical_internal_token_gen_op(k_token_t *token_next, k_tokenizer_t *tokenizer) {
    char *current = tokenizer->dynamic_source.walking;
    char *next = tokenizer->dynamic_source.walking + 1;
    
    // ++ , --
    if(*current == *next) {
        switch(*current) {
            case K_LANG_OPERATOR_ADD: {
                token_next->type = K_TOKEN_TYPE_INC; 
                memcpy(token_next->lexeme.ptr,"++" , 2);
            } break;
            case K_LANG_OPERATOR_SUB: {
                token_next->type = K_TOKEN_TYPE_DEC; 
                memcpy(token_next->lexeme.ptr,"--" , 2);
            } break;
        }
        
        u8 *len = (u8*)&token_next->lexeme.len;
        *len = 2;
        
        k_lexical_internal_advance_tokenizer(tokenizer);
        k_lexical_internal_advance_tokenizer(tokenizer);

        k_lang_array_commit(tokenizer->tokens, token_next);
        return token_next;
    } 
        
    // any of the += or *= or -=, etc
    // are handled in compilation
    // as these will just be back-to-back tokens
    switch(*current) {
        case K_LANG_OPERATOR_ADD: {
            token_next->type = K_TOKEN_TYPE_ADD;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_ADD;
        } break;
        case K_LANG_OPERATOR_SUB: {
            token_next->type = K_TOKEN_TYPE_SUB;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_SUB;
        } break;
        case K_LANG_OPERATOR_DIV: {
            token_next->type = K_TOKEN_TYPE_DIV;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_DIV;
        } break;
        case K_LANG_OPERATOR_MUL: {
            token_next->type = K_TOKEN_TYPE_MUL;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_MUL;
        } break;
        case K_LANG_OPERATOR_GREATER: {
            token_next->type = K_TOKEN_TYPE_MORE;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_GREATER;
        } break;
        case K_LANG_OPERATOR_LESS: {
            token_next->type = K_TOKEN_TYPE_LESS;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_LESS;
        } break;
        case K_LANG_OPERATOR_NOT: {
            token_next->type = K_TOKEN_TYPE_NOT;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_NOT;
        } break;
        case K_LANG_OPERATOR_EQ: {
            token_next->type = K_TOKEN_TYPE_EQ;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_EQ;
        } break;
        case K_LANG_OPERATOR_MOD: {
            token_next->type = K_TOKEN_TYPE_MOD;
            token_next->lexeme.ptr[0] = K_LANG_OPERATOR_MOD;
        } break;
        default: {
            __debugbreak(); // unknown op
        }
    }
    
    u8 *len = (u8*)&token_next->lexeme.len;
    *len = 1;
    
    k_lexical_internal_advance_tokenizer(tokenizer);
    k_lang_array_commit(tokenizer->tokens, token_next);
    return token_next;
}

/*
 =======================================================================================
internal function to generate a implements token from the current section of 
code in tokenizer. this is the expect "root" object of any tokenizer / script file
@token_next: the next token that will be generated
@tokenizer: parent tokenize object. holds source code and tokens
return: updated token_next
=======================================================================================
*/
static k_token_t *k_lexical_internal_token_gen_implements(k_token_t *token_next, k_tokenizer_t *tokenizer) {
    char *current = tokenizer->dynamic_source.walking;
    
    if(*current != K_LANG_SYMBOL_POUND) {
        __debugbreak(); // scripts need to begin with #implement script_name
    }
    ++current;
    
    while(*current != ' ') {++current;}
    ++current;
    if(k_lexical_internal_is_keyword_or_symbol_letter(*current) == k_false) {
        __debugbreak(); // expected implement name
    }
    token_next->type = K_TOKEN_TYPE_IMPLEMENT;
    
    char *lexeme = (char*)&token_next->lexeme.ptr[0];
    while(k_lexical_internal_is_character_terminator(*current) == k_false) {
        *lexeme++ = (char)*current++;
        u8 *len = &token_next->lexeme.len;
        *len = *len + 1;
    }    
    
    k_lexical_internal_advance_tokenizer_by(tokenizer, current - tokenizer->dynamic_source.walking);
    
    k_lang_array_commit(tokenizer->tokens, token_next);
    return token_next;
}

/*
 =======================================================================================
internal function to generate a number token from the current section of 
code in tokenizer.
@token_next: the next token that will be generated
@tokenizer: parent tokenize object. holds source code and tokens
return: updated token_next
=======================================================================================
*/
static k_token_t *k_lexical_internal_token_gen_number(k_token_t *token_next, k_tokenizer_t *tokenizer) {
    char *current = tokenizer->dynamic_source.walking;
    char *num_ptr = current;
    
    char nc = 0;

    boolean expect_floating = k_false;
    while(k_lexical_internal_is_digit(*num_ptr) == k_true || *num_ptr == K_LANG_SYMBOL_PERIOD) {
        expect_floating = expect_floating == k_false ? * num_ptr == K_LANG_SYMBOL_PERIOD : expect_floating;
        ++num_ptr;
    }
    
    if(k_lexical_internal_is_keyword_or_symbol_letter(*num_ptr) == k_true) {
        __debugbreak();
    }
    
    token_next->type = K_TOKEN_TYPE_NUMBER;
    if(expect_floating == k_true) {
        token_next->value_type = K_TOKEN_VALUE_TYPE_NUMBER;
        token_next->r_val = k_lexical_string_to_float(current, num_ptr - current);
        tokenizer->dynamic_source.walking += (num_ptr - current);
    } else {
        token_next->value_type = K_TOKEN_VALUE_TYPE_NUMBER;
        const char num_start = k_lexical_internal_advance_tokenizer(tokenizer);
        token_next->r_val = num_start - '0';
        
        nc = k_lexical_internal_advance_tokenizer(tokenizer);
        while(k_lexical_internal_is_digit(nc) == k_true) {
            s64 v = token_next->r_val;
            v *= 10;
            v += nc - '0';

            token_next->r_val = (r64)v;
            nc = k_lexical_internal_advance_tokenizer(tokenizer);
            if(k_lexical_internal_is_digit(nc) == k_false) {
                break;
            }
        }

        tokenizer->dynamic_source.walking--;

    }
    
    boolean is_long = expect_floating == k_true || token_next->r_val > 9 ? k_true : k_false;
    u8 *len_ptr = (u8*)&token_next->lexeme.len;
    if(is_long == k_true) {
        *len_ptr = num_ptr - current;
        memcpy(token_next->lexeme.ptr, current, num_ptr - current);
    } else {
        *len_ptr = 1;
        token_next->lexeme.ptr[0] = *current;
    }
    
    k_lang_array_commit(tokenizer->tokens, token_next);
    return token_next;
}

/*
 =======================================================================================
internal function to generate a symbol token from the current section of 
code in tokenizer.
@token_next: the next token that will be generated
@tokenizer: parent tokenize object. holds source code and tokens
return: updated token_next
=======================================================================================
*/
static k_token_t *k_lexical_internal_token_gen_symbol(k_token_t *token_next, k_tokenizer_t *tokenizer) {
    char lexeme = *tokenizer->dynamic_source.walking;
    
    switch(lexeme) {
        case K_LANG_SYMBOL_LEFT_PARENTHESES: {
            token_next->type = K_TOKEN_TYPE_LEFT_PARENTHESES;
        } break;
        case K_LANG_SYMBOL_RIGHT_PARENTHESES: {
            token_next->type = K_TOKEN_TYPE_RIGHT_PARENTHESES;
        } break;
        case K_LANG_SYMBOL_LEFT_BRACKET: {
            token_next->type = K_TOKEN_TYPE_LEFT_BRACKET;
        } break;
        case K_LANG_SYMBOL_RIGHT_BRACKET: {
            token_next->type = K_TOKEN_TYPE_RIGHT_BRACKET;
        } break;
        case K_LANG_SYMBOL_LEFT_BRACE: {
            token_next->type = K_TOKEN_TYPE_LEFT_BRACE;
        } break;
        case K_LANG_SYMBOL_RIGHT_BRACE:  {
            token_next->type = K_TOKEN_TYPE_RIGHT_BRACE;
        } break;
        case K_LANG_SYMBOL_COMMA:  {
            token_next->type = K_TOKEN_TYPE_COMMA;
        } break;
        case K_LANG_SYMBOL_SEMI_COLON: {
            token_next->type = K_TOKEN_TYPE_SEMI;
        } break;
        case K_LANG_SYMBOL_COLON: {
            token_next->type = K_TOKEN_TYPE_COLON;
        } break;
    }
    
    token_next->value_type = K_TOKEN_VALUE_TYPE_CHARACTER;
    token_next->lexeme.ptr[0] = lexeme;
    u8 *len_ptr = (u8*)&token_next->lexeme.len;
    *len_ptr = 1;
    
    token_next->c_val = *token_next->lexeme.ptr;
    
    k_lang_array_commit(tokenizer->tokens, token_next);
    
    k_lexical_internal_advance_tokenizer(tokenizer);
    return token_next;
}

/*
=======================================================================================
// Paul Hsieh hash. public domain
=======================================================================================
*/
#define stb__get16(p) ((p)[0] | ((p)[1] << 8))

/*
=======================================================================================
STB Nothings "stb_hash_fast" function. Public domain
note: stb_hash_fast -- Paul Hsieh's hash function (beats Bob Jenkins'?)
=======================================================================================
*/
unsigned int stb_hash_fast(void *p, int len) {
    unsigned char *q = (unsigned char *) p;
    unsigned int hash = len;

    if (len <= 0 || q == NULL) return 0;

    /* Main loop */
    for (;len > 3; len -= 4) {
        unsigned int val;
        hash +=  stb__get16(q);
        val   = (stb__get16(q+2) << 11);
        hash  = (hash << 16) ^ hash ^ val;
        q    += 4;
        hash += hash >> 11;
    }

    /* Handle end cases */
    switch (len) {
        case 3: hash += stb__get16(q);
            hash ^= hash << 16;
            hash ^= q[2] << 18;
            hash += hash >> 11;
            break;
        case 2: hash += stb__get16(q);
            hash ^= hash << 11;
            hash += hash >> 17;
            break;
        case 1: hash += q[0];
            hash ^= hash << 10;
            hash += hash >> 1;
            break;
        case 0: break;
    }

    /* Force "avalanching" of final 127 bits */
    hash ^= hash << 3;
    hash += hash >> 5;
    hash ^= hash << 4;
    hash += hash >> 17;
    hash ^= hash << 25;
    hash += hash >> 6;

    return hash;
}

/*
=======================================================================================
generates a constant string token from whats in quotes: ""
@token_next: to populate the string in
@tokenzier: tokenizer object
return: new token with populated string
=======================================================================================
*/
struct k_token_t *k_lexical_internal_token_gen_const_string(k_token_t *token_next, k_tokenizer_t *tokenizer) {
    char *current = tokenizer->dynamic_source.walking + 1;
    char *walking = current;
    do {
        *walking++;
    } while(*walking != '"');

    if(walking == current) {
        __debugbreak(); // empty string are not allowed
    }

    *walking = '\0';
    token_next->s_val = current;
    token_next->type = K_TOKEN_TYPE_STRING;
    token_next->value_type = K_TOKEN_VALUE_TYPE_STRING;

    k_lang_array_commit(tokenizer->tokens, token_next);
    k_lexical_internal_advance_tokenizer_by(tokenizer, (u8)((walking - current) + 1));   
    return token_next;
}

/*
 =======================================================================================
internal function to generate a keyword or identifier token from the current section of 
code in tokenizer.
@token_next: the next token that will be generated
@tokenizer: parent tokenize object. holds source code and tokens
return: updated token_next
=======================================================================================
*/
static k_token_t *k_lexical_internal_token_gen_keyword_or_ident(k_token_t *token_next, k_tokenizer_t *tokenizer) {
    char *current = tokenizer->dynamic_source.walking;
    if(k_lexical_internal_is_keyword_or_symbol_letter(*current) == k_false) {
        __debugbreak(); // bad keyword or ident
    }
    
    char *ptr = current;
    while(k_lexical_internal_is_keyword_or_symbol_letter(*ptr)) {++ptr;}
    const char floating_ptr_val = *ptr;
    *ptr++ = '\0';

    if(token_next->last && token_next->last->type == K_TOKEN_TYPE_FUNC) {
        printf("");
    }

    boolean found_keyword = k_false;
    for(u8 i = 0; i < sizeof(k_keywords) / sizeof(k_keywords[0]); ++i) {
        if(strcmp(current, k_keywords[i].key_word) == 0) {
            token_next->type = k_keywords[i].type;
            token_next->value_type = k_keywords[i].value_type;
            u8 *len = (u8*)&token_next->lexeme.len;
            *len = (u8)strlen(k_keywords[i].key_word);
            memcpy(token_next->lexeme.ptr, k_keywords[i].key_word, token_next->lexeme.len);
            token_next->s_val = token_next->lexeme.ptr;
            found_keyword = k_true;
            break;
        }
    }
    
    if(found_keyword == k_false) {
        // didnt find a keyword so replace the ptr with what it used to be
        // is it could be part of the ident or some other lexical token
        --ptr;
        *ptr = floating_ptr_val;
        token_next->type = K_TOKEN_TYPE_IDENT;
        token_next->value_type = K_TOKEN_VALUE_TYPE_STRING;
        u8 *len = (u8 *)&token_next->lexeme.len;
        *len = (u8)(ptr - current);
        memcpy(token_next->lexeme.ptr, current, token_next->lexeme.len);
        token_next->s_val = token_next->lexeme.ptr;

        if(token_next->last->type != K_TOKEN_TYPE_FUNC) {
            boolean found = k_false;
            k_token_t *look_back_token = token_next->last;
            while(look_back_token != NULL) {
                look_back_token = look_back_token->last;
                if(look_back_token->type == K_TOKEN_TYPE_IMPLEMENT) {
                    found = k_false;
                    break; // not found
                }
                if(look_back_token->type == K_TOKEN_TYPE_FUNC) {
                    k_token_t *str_tok = look_back_token + 1; // found a function, check if right one
                    if(strcmp(str_tok->lexeme.ptr, token_next->lexeme.ptr) == 0) {
                        // found a function 
                        found = k_true;
                        break;
                    }
                }                
            }
            if(found == k_true) {
                // found matching function 
                token_next->type = K_TOKEN_TYPE_CALL;
            }
        }
        // hash strings that are not keywords
        u64 *hash = &token_next->lexeme.hash;
        *hash = stb_hash_fast(token_next->lexeme.ptr, token_next->lexeme.len);
    }
    k_lang_array_commit(tokenizer->tokens, token_next);
    
    k_lexical_internal_advance_tokenizer_by(tokenizer, (u8)(ptr - current));    
    return token_next;
}

/*
=======================================================================================
internal tokenizer loop to generate tokens from the source code
@source: the source code, as plain text.
=======================================================================================
*/
static k_tokenizer_t *k_tokenizer_generate(k_tokenizer_t *tokenizer) {
    char *p = tokenizer->dynamic_source.start;
    
    for(;;) {
        k_token_t *token_next = k_lang_array_next(tokenizer->tokens);
        static k_token_t *token_last = NULL;
        
        if(token_last == NULL) {
            token_last = token_next;
        } else {
            token_next->last = token_last;
            token_last->next = token_next;
        }
        
        try_again:
        
        char c = *tokenizer->dynamic_source.walking;
        switch(c) {
            case K_LANG_CHARACTER_EOF: {
                token_next->type = K_TOKEN_TYPE_EOF;
                k_lang_array_commit(tokenizer->tokens, token_next);
                
                tokenizer->token_start = k_lang_array_ptr(tokenizer->tokens);
                tokenizer->token_walking = tokenizer->token_start;
                tokenizer->token_end = tokenizer->token_start + k_lang_array_count(tokenizer->tokens);
                return tokenizer;
            };
            case K_LANG_SYMBOL_POUND: {
                token_next = k_lexical_internal_token_gen_implements(token_next, tokenizer);
            } break;
            case K_LANG_NUMERIC_0:
            case K_LANG_NUMERIC_1:
            case K_LANG_NUMERIC_2:
            case K_LANG_NUMERIC_3:
            case K_LANG_NUMERIC_4:
            case K_LANG_NUMERIC_5:
            case K_LANG_NUMERIC_6:
            case K_LANG_NUMERIC_7:
            case K_LANG_NUMERIC_8:
            case K_LANG_NUMERIC_9: {
                token_next = k_lexical_internal_token_gen_number(token_next, tokenizer);
            } break;
            case K_LANG_OPERATOR_ADD:
            case K_LANG_OPERATOR_SUB:
            case K_LANG_OPERATOR_DIV:
            case K_LANG_OPERATOR_MUL:
            case K_LANG_OPERATOR_GREATER:
            case K_LANG_OPERATOR_LESS:
            case K_LANG_OPERATOR_MOD:
            case K_LANG_OPERATOR_NOT:
            case K_LANG_OPERATOR_EQ: {
                token_next = k_lexical_internal_token_gen_op(token_next, tokenizer);
            } break;
            case K_LANG_SYMBOL_LEFT_PARENTHESES:
            case K_LANG_SYMBOL_RIGHT_PARENTHESES:
            case K_LANG_SYMBOL_LEFT_BRACKET:
            case K_LANG_SYMBOL_RIGHT_BRACKET:
            case K_LANG_SYMBOL_LEFT_BRACE:
            case K_LANG_SYMBOL_RIGHT_BRACE: 
            case K_LANG_SYMBOL_COMMA: 
            case K_LANG_SYMBOL_SEMI_COLON:
            case K_LANG_SYMBOL_COLON: {
                token_next = k_lexical_internal_token_gen_symbol(token_next, tokenizer);
            } break;
            case K_LANG_CHARACTER_TERMINATOR_0:    
            case K_LANG_CHARACTER_TERMINATOR_1:
            case K_LANG_CHARACTER_TERMINATOR_2:
            case K_LANG_CHARACTER_TERMINATOR_3:
            case K_LANG_CHARACTER_TERMINATOR_4:
            case K_LANG_CHARACTER_TERMINATOR_5: {
                k_lexical_internal_advance_tokenizer(tokenizer);
                goto try_again;
            } break;
            case K_LANG_CHARACTER_A:
            case K_LANG_CHARACTER_B:
            case K_LANG_CHARACTER_C:
            case K_LANG_CHARACTER_D:
            case K_LANG_CHARACTER_E:
            case K_LANG_CHARACTER_F:
            case K_LANG_CHARACTER_G:
            case K_LANG_CHARACTER_H:
            case K_LANG_CHARACTER_I:
            case K_LANG_CHARACTER_J:
            case K_LANG_CHARACTER_K:
            case K_LANG_CHARACTER_L:
            case K_LANG_CHARACTER_M:
            case K_LANG_CHARACTER_N:
            case K_LANG_CHARACTER_O:
            case K_LANG_CHARACTER_P:
            case K_LANG_CHARACTER_Q:
            case K_LANG_CHARACTER_R:
            case K_LANG_CHARACTER_S:
            case K_LANG_CHARACTER_T:
            case K_LANG_CHARACTER_U:
            case K_LANG_CHARACTER_V:
            case K_LANG_CHARACTER_W:
            case K_LANG_CHARACTER_X:
            case K_LANG_CHARACTER_Y:
            case K_LANG_CHARACTER_Z:
            case K_LANG_CHARACTER_UNDER_SCORE: {
                token_next = k_lexical_internal_token_gen_keyword_or_ident(token_next, tokenizer);
            } break;
            case K_LANG_SYMBOL_DOUBLE_QUOTE: {
                token_next = k_lexical_internal_token_gen_const_string(token_next, tokenizer);
            } break;
            default: {
                __debugbreak(); // bad token
            }
        }
        
        token_last = k_lexical_internal_link_tokens(token_next, token_last);
    }
}

/*
 =================================================
 -- API FUNCTIONS: to be called externally
=================================================
*/

void k_tokenizer_print_token_value(const k_token_t *token) {
    if(token->value_type == K_TOKEN_VALUE_TYPE_NONE) {
        printf("%s\n", token->lexeme.ptr);
        return;
    } 
    
    switch(token->value_type) {
        case K_TOKEN_VALUE_TYPE_CHARACTER: {
            printf("%c\n", token->c_val);
        } break;
        case K_TOKEN_VALUE_TYPE_NUMBER: {
            printf("%.6f\n", token->r_val);
        } break;
        case K_TOKEN_VALUE_TYPE_BOOLEAN: {
            printf("%s\n", token->b_val == 0 ? "false" : "true");
        } break;
        case K_TOKEN_VALUE_TYPE_ENUM: {
            __debugbreak(); // todo
        } break;
        case K_TOKEN_VALUE_TYPE_POINTER: {
            printf("%p\n", token->p_val);
        } break;
        case K_TOKEN_VALUE_TYPE_STRING: {
            printf("%s\n", token->s_val);
        } break;
        default: {
            printf("unknown token value type\n");
        };
    }
}

const k_lang_array_handle_t *k_tokenizer_init(const char *source) {
    if(tokenizer_list.handles == NULL) {
        tokenizer_list.handles = k_lang_array_create(K_LANG_TOKENIZER_LIST_LENGTH, sizeof(k_tokenizer_t));
    }
    
    k_tokenizer_t *tokenizer = k_lang_array_next(tokenizer_list.handles);
    tokenizer->src = source;
    u16 *p = (u16*)&tokenizer->len;
    *p = (u16)strlen(source);
    
    tokenizer->tokens = k_lang_array_create(K_TOKEN_MAX_ENTRIES_TO_TOKENIZER, sizeof(k_token_t));
    tokenizer->dynamic_source.start = (char*)source;
    tokenizer->dynamic_source.walking = (char*)source;
    tokenizer->dynamic_source.end = (char*)(source + *p);
    tokenizer = k_tokenizer_generate(tokenizer);
    tokenizer->token_start = k_lang_array_ptr(tokenizer->tokens);
    tokenizer->token_walking = k_lang_array_ptr(tokenizer->tokens);
    tokenizer->token_end = tokenizer->token_start + (k_lang_array_count(tokenizer->tokens) - 1);
    
    k_lang_array_commit(tokenizer_list.handles, tokenizer);
    
    return tokenizer->tokens;
}