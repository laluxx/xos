/// hir_module.c — HIR function ownership, verification and call graph
//// Implementation
#include "hir.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool fail(char *err, size_t cap, const char *message) {
  if (err && cap) snprintf(err,cap,"%s",message);
  return false;
}
static char *own(const char *s) {
  size_t n=strlen(s)+1;
  char *p=malloc(n);
  if(p)memcpy(p,s,n);
  return p;
}
static bool valid_name(const char *p) {
  if(!p || !*p)return false;
  for(size_t n=0; *p; ++p,++n) {
    unsigned char c=(unsigned char)*p;
    if(n>=255)return false;
    if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
         (c>='0'&&c<='9')||c=='_'||c=='.'||c=='$'||
         c=='@'||c=='!'||c=='?'||c=='/'||c==':'||c=='-'))return false;
  }
  return true;
}
void hir_module_free(hir_module_t *m) {
  if(!m)return;
  for(size_t i=0;i<m->count;i++){
    free(m->definitions[i].name);
    ir_func_free(&m->definitions[i].body);
  }
  free(m->definitions); free(m->entry_name);
  memset(m,0,sizeof(*m));
}
static size_t index_of(const hir_module_t *m, const char *name) {
  if (!m||!name)return SIZE_MAX;
  for(size_t i=0;i<m->count;i++)
    if(strcmp(m->definitions[i].name,name)==0)return i;
  return SIZE_MAX;
}
const hir_func_t *hir_module_find(const hir_module_t *m,const char *name) {
  size_t i=index_of(m,name);
  return i==SIZE_MAX?NULL:&m->definitions[i].body;
}
bool hir_module_add(hir_module_t *m,const char *name,const hir_func_t *body,
                    char *err,size_t cap) {
  if(!m||!body||!valid_name(name))return fail(err,cap,"invalid HIR function name or body");
  if(m->count>=4096)return fail(err,cap,"HIR module definition limit reached");
  if(index_of(m,name)!=SIZE_MAX)return fail(err,cap,"duplicate HIR function name");
  char diagnostic[256]={0};
  if(!ir_verify(body,diagnostic,sizeof(diagnostic))) {
    if(err&&cap)snprintf(err,cap,"invalid HIR function '%s': %.160s",name,diagnostic);
    return false;
  }
  char *copy=own(name);
  if(!copy)return fail(err,cap,"HIR name allocation failed");
  hir_func_t duplicate={0};
  if(!ir_func_clone(body,&duplicate)) {
    free(copy);ir_func_free(&duplicate);
    return fail(err,cap,"HIR function cloning failed");
  }
  if(m->count==m->capacity) {
    size_t new_cap=m->capacity?m->capacity*2:8;
    if(new_cap>4096)new_cap=4096;
    hir_definition_t *next=realloc(m->definitions,new_cap*sizeof(*next));
    if(!next){free(copy);ir_func_free(&duplicate);return fail(err,cap,"HIR module allocation failed");}
    m->definitions=next;m->capacity=new_cap;
  }
  m->definitions[m->count++]=(hir_definition_t){.name=copy,.body=duplicate};
  return true;
}
bool hir_module_set_entry(hir_module_t *m,const char *name,char *err,size_t cap) {
  if(!m)return fail(err,cap,"null HIR module");
  if(name && index_of(m,name)==SIZE_MAX)return fail(err,cap,"unknown HIR entry point");
  char *next=name?own(name):NULL;
  if(name&&!next)return fail(err,cap,"HIR entry allocation failed");
  free(m->entry_name);m->entry_name=next;
  return true;
}
bool hir_module_verify(const hir_module_t *m,char *err,size_t cap) {
  if(!m||m->count>4096||m->count>m->capacity||
     (m->count&&!m->definitions))return fail(err,cap,"invalid HIR module storage");
  for(size_t i=0;i<m->count;i++) {
    const hir_definition_t *d=&m->definitions[i];
    if(!valid_name(d->name))return fail(err,cap,"invalid HIR name");
    for(size_t j=0;j<i;j++)
      if(strcmp(d->name,m->definitions[j].name)==0)
        return fail(err,cap,"duplicate HIR function");
    char diagnostic[256]={0};
    if(!ir_verify(&d->body,diagnostic,sizeof(diagnostic))) {
      if(err&&cap)snprintf(err,cap,"HIR verification failed for %.70s: %.160s",d->name,diagnostic);
      return false;
    }
  }
  if(m->entry_name&&index_of(m,m->entry_name)==SIZE_MAX)
    return fail(err,cap,"unresolved HIR entry point");
  return true;
}
bool hir_module_clone(const hir_module_t *src,hir_module_t *dst,char *err,size_t cap) {
  if(!dst||!src||dst==src||dst->count||dst->definitions||dst->entry_name)
    return fail(err,cap,"HIR clone requires empty independent destination");
  if(!hir_module_verify(src,err,cap))return false;
  hir_module_t tmp={0};
  for(size_t i=0;i<src->count;i++) {
    if(!hir_module_add(&tmp,src->definitions[i].name,&src->definitions[i].body,err,cap)) {
      hir_module_free(&tmp);return false;
    }
  }
  if(!hir_module_set_entry(&tmp,src->entry_name,err,cap)){
    hir_module_free(&tmp);return false;
  }
  *dst=tmp;
  return true;
}

bool hir_callgraph_build(const hir_module_t *m,hir_callgraph_t *out,
                         char *err,size_t cap) {
  if(!out||out->edges||out->count)return fail(err,cap,"call graph destination must be empty");
  if(!hir_module_verify(m,err,cap))return false;
  unsigned char *edges=calloc(m->count?m->count*m->count:1,1);
  if(!edges)return fail(err,cap,"call graph allocation failed");
  hir_callgraph_t result={.count=m->count,.edges=edges};
  for(size_t i=0;i<m->count;i++) {
    const hir_func_t *f=&m->definitions[i].body;
    for(size_t j=0;j<f->len;j++) {
      const hir_inst_t *in=&f->data[j];
      if(in->op!=IR_CALL)continue;
      if(!in->symbol){result.indirect_calls++;continue;}
      size_t callee=index_of(m,in->symbol);
      /* Internal machine symbols are mdfn_<HIR-name>.  Only this exact
       * canonical prefix is normalized; no broad suffix guessing. */
      if(callee==SIZE_MAX && strncmp(in->symbol,"mdfn_",5)==0)
        callee=index_of(m,in->symbol+5);
      if(callee==SIZE_MAX)result.unresolved_calls++;
      else edges[i*m->count+callee]=1;
    }
  }
  *out=result;
  return true;
}
void hir_callgraph_free(hir_callgraph_t *g) {
  if(g){free(g->edges);memset(g,0,sizeof(*g));}
}
size_t hir_callgraph_reachable(const hir_callgraph_t *g,size_t entry,
                               unsigned char *reachable) {
  if(!g||!reachable||!g->edges||entry>=g->count)return 0;
  memset(reachable,0,g->count);
  reachable[entry]=1;
  size_t count=1;
  bool changed=true;
  while(changed){
    changed=false;
    for(size_t i=0;i<g->count;i++)if(reachable[i])
      for(size_t j=0;j<g->count;j++)if(g->edges[i*g->count+j]&&!reachable[j]){
        reachable[j]=1;count++;changed=true;
      }
  }
  return count;
}
/* Kosaraju with explicit DFS stacks. O(V^2) for the dense bit matrix;
 * avoids recursive stack overflow and cubic transitive-closure memory work. */
typedef struct { size_t vertex; size_t next; } hir_dfs_frame_t;
bool hir_callgraph_scc(const hir_callgraph_t *g,size_t *components,size_t *out_count) {
  if(!g||!components||!out_count||!g->edges||g->count>4096)return false;
  size_t n=g->count;
  unsigned char *seen=calloc(n?n:1,1);
  size_t *order=malloc((n?n:1)*sizeof(*order));
  size_t *stack=malloc((n?n:1)*sizeof(*stack));
  hir_dfs_frame_t *frames=malloc((n?n:1)*sizeof(*frames));
  if(!seen||!order||!stack||!frames){
    free(seen);free(order);free(stack);free(frames);return false;
  }
  size_t ordered=0;
  for(size_t start=0;start<n;start++) {
    if(seen[start])continue;
    size_t depth=1;
    frames[0]=(hir_dfs_frame_t){start,0};seen[start]=1;
    while(depth){
      hir_dfs_frame_t *top=&frames[depth-1];
      while(top->next<n && (!g->edges[top->vertex*n+top->next]||seen[top->next]))
        top->next++;
      if(top->next==n){order[ordered++]=top->vertex;depth--;continue;}
      size_t child=top->next++;
      seen[child]=1;
      frames[depth++]=(hir_dfs_frame_t){child,0};
    }
  }
  memset(seen,0,n);
  size_t groups=0;
  while(ordered){
    size_t root=order[--ordered];
    if(seen[root])continue;
    size_t depth=1;stack[0]=root;seen[root]=1;
    components[root]=groups;
    while(depth){
      size_t v=stack[--depth];
      for(size_t u=0;u<n;u++)if(g->edges[u*n+v]&&!seen[u]){
        seen[u]=1;components[u]=groups;stack[depth++]=u;
      }
    }
    groups++;
  }
  *out_count=groups;
  free(seen);free(order);free(stack);free(frames);
  return true;
}
static void quoted(FILE *out,const char *s,bool json) {
  fputc('"',out);
  for(;*s;s++){
    if(*s=='"'||*s=='\\')fputc('\\',out);
    if(json&&*s=='\n')fputs("\\n",out);
    else fputc(*s,out);
  }
  fputc('"',out);
}
bool hir_callgraph_write(FILE *out,const hir_module_t *m,bool json,
                          char *err,size_t cap) {
  if(!out)return fail(err,cap,"null call graph output");
  hir_callgraph_t g={0};
  if(!hir_callgraph_build(m,&g,err,cap))return false;
  if(json){
    fputs("{\"functions\":[",out);
    for(size_t i=0;i<m->count;i++) {
      if(i)fputc(',',out);
      quoted(out,m->definitions[i].name,true);
    }
    fputs("],\"entry\":",out);
    if(m->entry_name)quoted(out,m->entry_name,true);else fputs("null",out);
    fputs(",\"edges\":[",out);
    bool comma=false;
    for(size_t i=0;i<g.count;i++)for(size_t j=0;j<g.count;j++)
      if(g.edges[i*g.count+j]) {
        if(comma)fputc(',',out);
        fprintf(out,"[%zu,%zu]",i,j);comma=true;
      }
    fprintf(out,"],\"external_calls\":%zu,\"indirect_calls\":%zu}\n",
            g.unresolved_calls,g.indirect_calls);
  } else {
    fputs("digraph HIR {\n",out);
    for(size_t i=0;i<m->count;i++){
      fputs("  ",out);quoted(out,m->definitions[i].name,false);
      if(m->entry_name&&!strcmp(m->entry_name,m->definitions[i].name))
        fputs(" [shape=doublecircle]",out);
      fputs(";\n",out);
    }
    for(size_t i=0;i<g.count;i++)for(size_t j=0;j<g.count;j++)
      if(g.edges[i*g.count+j]){
        fputs("  ",out);quoted(out,m->definitions[i].name,false);
        fputs(" -> ",out);quoted(out,m->definitions[j].name,false);
        fputs(";\n",out);
      }
    fputs("}\n",out);
  }
  bool ok=!ferror(out);
  hir_callgraph_free(&g);
  return ok?true:fail(err,cap,"call graph output failed");
}
