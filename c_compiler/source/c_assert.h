/* 
============================================================================================================
c_assert.h - general asserts
written by kyle langley in 2026 as a portfolio piece, seeking employement
No "AI", "Agent" or other generative large-language models was used in any part of this code base
============================================================================================================ 
*/

#if !defined(_C_ASSERT_H_)
#define _C_ASSERT_H_

#include <stdio.h>
#include <string.h>

#define c_statement(v) do{v}while(0)

#define c_assert_break_impl() (*(int*)0 = 0xABCD)
#define c_assert_fix_impl(a, b) (a = b)

#if SHIP_MODE
#define c_assert(c)
#define c_assert_fix(c, a, b)
#else
#define c_assert(c) c_statement( if (!(c)){ c_assert_break_impl(); } )
#define c_assert_fix(c, a, b) c_statement(if(!(c)) {c_assert_fix_impl((a), (b)); printf("c assert fixup happened %s : %d\n", __FILE__, __LINE__);})
#endif

#define c_assert_implies(a,b) c_assert(!(a) || (b))
#define c_assert_if(a,b) c_assert((a) == (b))
#define c_assert_fix_if(c, a, b) c_assert_fix((c), (a), (b))

#endif

