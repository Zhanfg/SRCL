/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "srcl/conflict.h"
int main(void)
{
    unsigned long cases = 0;
    for (unsigned oa=1; oa<=2; ++oa)
    for (unsigned ob=1; ob<=2; ++ob)
    for (unsigned a=0; a<8; ++a)
    for (unsigned b=a+1; b<=8; ++b)
    for (unsigned c=0; c<8; ++c)
    for (unsigned d=c+1; d<=8; ++d)
    for (unsigned m=1; m<=2; ++m)
    for (unsigned n=1; n<=2; ++n) {
        struct srcl_request x={oa,a,b,(enum srcl_access)m};
        struct srcl_request y={ob,c,d,(enum srcl_access)n};
        int expected=0;
        if (oa==ob && (m==SRCL_WRITE || n==SRCL_WRITE))
            for (unsigned i=a;i<b;++i)
                if (i>=c && i<d) expected=1;
        assert(srcl_classify(&x,&y)==expected);
        assert(srcl_classify(&y,&x)==expected);
        ++cases;
    }
    struct srcl_request x={1,UINT64_MAX-1,UINT64_MAX,SRCL_WRITE};
    struct srcl_request y=x;
    assert(srcl_classify(&x,&y)==SRCL_CONFLICT);
    y.end=y.begin;
    assert(srcl_classify(&x,&y)==SRCL_INVALID);
    assert(srcl_classify(NULL,&x)==SRCL_INVALID);
    y=x; y.object_id=0;
    assert(srcl_classify(&x,&y)==SRCL_INVALID);
    y=x; y.access=(enum srcl_access)0;
    assert(srcl_classify(&x,&y)==SRCL_INVALID);
    printf("PASS: %lu finite-domain pairs plus boundary cases\n",cases);
    return 0;
}
