/// hir_c_frontend.c — verified C AST adapter into language-neutral HIR
//// Diagnostics, immutable inputs, and transactional SSA lowering
#include "hir_c_frontend.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool fail(char *err,size_t cap,const char *why) {
  if(err&&cap)snprintf(err,cap,"C→HIR: %s",why);
  return false;
}

bool hir_c_lower_i64(const hir_c_function_t *source,hir_func_t *destination,
                     char *err,size_t err_len) {
  hir_sem_tree_t tree={0};
  int *values=NULL;
  bool ok=false;
  if(err&&err_len)err[0]=0;
  if(!source||!destination||destination->len||destination->data||
     !source->name||!source->parameters||!source->nodes||
     source->parameter_count>8||source->node_count==0||
     source->node_count>HIR_SEM_MAX_NODES||source->root>=source->node_count)
    return fail(err,err_len,"invalid or nonempty translation unit");
  hir_c_layout_t width;
  if(!hir_c_scalar_layout(source->target,HIR_C_LLONG,&width)||width.bits!=64)
    return fail(err,err_len,"signed long long must be 64 bits");
  if(!hir_sem_init(&tree,source->name))goto done;
  for(size_t i=0;i<source->parameter_count;i++)
    if(!source->parameters[i]||
       !hir_sem_param(&tree,source->parameters[i],HIR_SEM_I64))goto done;
  values=malloc(source->node_count*sizeof(*values));
  if(!values)goto done;
  for(size_t i=0;i<source->node_count;i++) {
    const hir_c_ast_node_t *node=&source->nodes[i];
    /* Validate only operands the particular AST constructor owns.  A
     * parameter or literal carries no child indices. */
    int v=-1;
    switch(node->kind) {
      case HIR_C_AST_PARAMETER:
        if(node->type!=HIR_C_LLONG||node->integer<0||
           (uint64_t)node->integer>=source->parameter_count)goto done;
        v=hir_sem_reference(&tree,source->parameters[node->integer],HIR_SEM_I64);
        break;
      case HIR_C_AST_INTEGER:
        if(node->type!=HIR_C_LLONG)goto done;
        v=hir_sem_literal(&tree,node->integer);
        break;
      case HIR_C_AST_ADD:case HIR_C_AST_SUB:case HIR_C_AST_MUL:
        if(node->type!=HIR_C_LLONG||node->left<0||node->right<0||
           node->left>=(int)i||node->right>=(int)i)goto done;
        v=hir_sem_binary(&tree,node->kind==HIR_C_AST_ADD?HIR_SEM_ADD:
          node->kind==HIR_C_AST_SUB?HIR_SEM_SUB:HIR_SEM_MUL,
          values[node->left],values[node->right]);
        break;
      case HIR_C_AST_EQ:case HIR_C_AST_LT:
        if(node->type!=HIR_C_INT||node->left<0||node->right<0||
           node->left>=(int)i||node->right>=(int)i)goto done;
        v=hir_sem_binary(&tree,node->kind==HIR_C_AST_EQ?HIR_SEM_EQ:HIR_SEM_LT,
                         values[node->left],values[node->right]);
        break;
      case HIR_C_AST_CONDITIONAL:
        if(node->type!=HIR_C_LLONG||node->left<0||
           node->right<0||node->third<0||node->left>=(int)i||
           node->right>=(int)i||node->third>=(int)i)goto done;
        v=hir_sem_guard(&tree,values[node->left],
                        values[node->right],values[node->third]);
        break;
      default:goto done;
    }
    if(v<0)goto done;
    values[i]=v;
  }
  if(!hir_sem_set_root(&tree,values[source->root]))goto done;
  ok=hir_sem_verify(&tree,err,err_len)&&
     hir_sem_lower(&tree,destination,err,err_len);
done:
  if(!ok&&err&&err_len&&!err[0])fail(err,err_len,"invalid AST, C type, or scope");
  free(values);
  hir_sem_free(&tree);
  return ok;
}
