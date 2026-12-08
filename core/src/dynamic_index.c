/* SPDX-License-Identifier: GPL-2.0-only */
#include "srcl/dynamic_index.h"
#include <errno.h>
#define NIL SIZE_MAX
static unsigned height(const struct srcl_dyn *d,size_t i)
{
    return i==NIL ? 0 : d->nodes[i].height;
}
static uint64_t max64(uint64_t a,uint64_t b) { return a>b?a:b; }
static int keycmp(uint64_t obj,uint64_t begin,uint64_t tag,
                  const struct srcl_dyn_node *n)
{
    if(obj!=n->request.object_id) return obj<n->request.object_id?-1:1;
    if(begin!=n->request.begin) return begin<n->request.begin?-1:1;
    return tag==n->tag?0:tag<n->tag?-1:1;
}
/* The summary covers only the greatest object identity in this subtree.
 * It suffices when a prefix search reaches a node of the queried object. */
static void summarize(const struct srcl_dyn *d,struct srcl_dyn_node *n)
{
    unsigned l=height(d,n->left),r=height(d,n->right);
    n->height=1+(l>r?l:r);
    n->last_object=n->request.object_id;
    n->last_end=n->request.end;
    n->last_write_end=n->request.access==SRCL_WRITE?n->request.end:0;
    if(n->left!=NIL) {
        const struct srcl_dyn_node *x=&d->nodes[n->left];
        if(x->last_object==n->last_object) {
            n->last_end=max64(n->last_end,x->last_end);
            n->last_write_end=max64(n->last_write_end,x->last_write_end);
        }
    }
    if(n->right!=NIL) {
        const struct srcl_dyn_node *x=&d->nodes[n->right];
        if(x->last_object==n->last_object) {
            n->last_end=max64(n->last_end,x->last_end);
            n->last_write_end=max64(n->last_write_end,x->last_write_end);
        } else {
            n->last_object=x->last_object;
            n->last_end=x->last_end;
            n->last_write_end=x->last_write_end;
        }
    }
}
static void refresh(struct srcl_dyn *d,size_t i) { summarize(d,&d->nodes[i]); }
static size_t rotate_left(struct srcl_dyn *d,size_t i)
{
    size_t j=d->nodes[i].right;
    d->nodes[i].right=d->nodes[j].left; d->nodes[j].left=i;
    refresh(d,i); refresh(d,j); return j;
}
static size_t rotate_right(struct srcl_dyn *d,size_t i)
{
    size_t j=d->nodes[i].left;
    d->nodes[i].left=d->nodes[j].right; d->nodes[j].right=i;
    refresh(d,i); refresh(d,j); return j;
}
static size_t balance(struct srcl_dyn *d,size_t i)
{
    refresh(d,i);
    size_t l=d->nodes[i].left,r=d->nodes[i].right;
    int diff=(int)height(d,l)-(int)height(d,r);
    if(diff>1) {
        if(height(d,d->nodes[l].right)>height(d,d->nodes[l].left))
            d->nodes[i].left=rotate_left(d,l);
        return rotate_right(d,i);
    }
    if(diff< -1) {
        if(height(d,d->nodes[r].left)>height(d,d->nodes[r].right))
            d->nodes[i].right=rotate_right(d,r);
        return rotate_left(d,i);
    }
    return i;
}
int srcl_dyn_init(struct srcl_dyn *d,struct srcl_dyn_node *storage,size_t capacity)
{
    if(!d || (capacity && !storage) || capacity>SIZE_MAX/sizeof(*storage))
        return EINVAL;
    *d=(struct srcl_dyn){storage,NIL,capacity?0:NIL,0,capacity};
    for(size_t i=0;i<capacity;++i)
        storage[i]=(struct srcl_dyn_node){.left=i+1<capacity?i+1:NIL,.right=NIL};
    return 0;
}
static size_t find(const struct srcl_dyn *d,uint64_t obj,uint64_t begin,uint64_t tag)
{
    size_t i=d->root;
    while(i!=NIL) {
        const struct srcl_dyn_node *n=&d->nodes[i];
        int c=keycmp(obj,begin,tag,n);
        if(!c) return i;
        i=c<0?n->left:n->right;
    }
    return NIL;
}
static size_t insert_at(struct srcl_dyn *d,size_t root,size_t i)
{
    if(root==NIL) return i;
    struct srcl_dyn_node *n=&d->nodes[root],*x=&d->nodes[i];
    int c=keycmp(x->request.object_id,x->request.begin,x->tag,n);
    if(c<0) n->left=insert_at(d,n->left,i);
    else n->right=insert_at(d,n->right,i);
    return balance(d,root);
}
int srcl_dyn_insert(struct srcl_dyn *d,const struct srcl_request *r,uint64_t tag)
{
    if(!d || srcl_classify(r,r)==SRCL_INVALID) return EINVAL;
    struct srcl_request copy=*r;
    if(find(d,copy.object_id,copy.begin,tag)!=NIL) return EEXIST;
    if(d->free_head==NIL) return ENOSPC;
    size_t i=d->free_head;
    d->free_head=d->nodes[i].left;
    d->nodes[i]=(struct srcl_dyn_node){.request=copy,.tag=tag,.left=NIL,.right=NIL};
    refresh(d,i);
    d->root=insert_at(d,d->root,i);
    ++d->count; return 0;
}
static size_t erase(struct srcl_dyn *d,size_t i,uint64_t obj,uint64_t begin,uint64_t tag)
{
    struct srcl_dyn_node *n=&d->nodes[i];
    int c=keycmp(obj,begin,tag,n);
    if(c<0) n->left=erase(d,n->left,obj,begin,tag);
    else if(c>0) n->right=erase(d,n->right,obj,begin,tag);
    else if(n->left==NIL || n->right==NIL) {
        size_t child=n->left==NIL?n->right:n->left;
        *n=(struct srcl_dyn_node){.left=d->free_head,.right=NIL};
        d->free_head=i;
        return child;
    } else {
        size_t j=n->right;
        while(d->nodes[j].left!=NIL) j=d->nodes[j].left;
        n->request=d->nodes[j].request; n->tag=d->nodes[j].tag;
        n->right=erase(d,n->right,n->request.object_id,n->request.begin,n->tag);
    }
    return balance(d,i);
}
int srcl_dyn_remove(struct srcl_dyn *d,uint64_t obj,uint64_t begin,uint64_t tag)
{
    if(!d || !obj) return EINVAL;
    if(find(d,obj,begin,tag)==NIL) return ENOENT;
    d->root=erase(d,d->root,obj,begin,tag); --d->count; return 0;
}
enum srcl_relation srcl_dyn_query(const struct srcl_dyn *d,const struct srcl_request *r)
{
    if(!d || srcl_classify(r,r)==SRCL_INVALID) return SRCL_INVALID;
    size_t i=d->root;
    while(i!=NIL) {
        const struct srcl_dyn_node *n=&d->nodes[i];
        if(n->request.object_id>r->object_id ||
           (n->request.object_id==r->object_id && n->request.begin>=r->end)) {
            i=n->left; continue;
        }
        if(n->request.object_id==r->object_id) {
            if(srcl_classify(&n->request,r)==SRCL_CONFLICT) return SRCL_CONFLICT;
            if(n->left!=NIL) {
                const struct srcl_dyn_node *l=&d->nodes[n->left];
                uint64_t end=r->access==SRCL_READ?l->last_write_end:l->last_end;
                if(l->last_object==r->object_id && end>r->begin)
                    return SRCL_CONFLICT;
            }
        }
        i=n->right;
    }
    return SRCL_COMPATIBLE;
}
static int audit(const struct srcl_dyn *d,size_t i,size_t low,size_t high,
                 size_t depth,size_t *seen)
{
    if(i==NIL) return 1;
    if(i>=d->capacity || depth>2*sizeof(size_t)*8 || ++*seen>d->count) return 0;
    const struct srcl_dyn_node *n=&d->nodes[i];
    if(srcl_classify(&n->request,&n->request)==SRCL_INVALID ||
       (low!=NIL && keycmp(n->request.object_id,n->request.begin,n->tag,&d->nodes[low])<=0) ||
       (high!=NIL && keycmp(n->request.object_id,n->request.begin,n->tag,&d->nodes[high])>=0))
        return 0;
    if(!audit(d,n->left,low,i,depth+1,seen) || !audit(d,n->right,i,high,depth+1,seen))
        return 0;
    int diff=(int)height(d,n->left)-(int)height(d,n->right);
    struct srcl_dyn_node copy=*n; summarize(d,&copy);
    return diff>=-1 && diff<=1 && copy.height==n->height &&
        copy.last_object==n->last_object && copy.last_end==n->last_end &&
        copy.last_write_end==n->last_write_end;
}
int srcl_dyn_check(const struct srcl_dyn *d)
{
    if(!d || d->count>d->capacity) return 0;
    size_t seen=0;
    if(!audit(d,d->root,NIL,NIL,0,&seen) || seen!=d->count) return 0;
    for(size_t i=d->free_head;i!=NIL;i=d->nodes[i].left) {
        if(i>=d->capacity || ++seen>d->capacity) return 0;
        const struct srcl_dyn_node *n=&d->nodes[i];
        if(n->request.object_id!=0) return 0;
    }
    return seen==d->capacity;
}
