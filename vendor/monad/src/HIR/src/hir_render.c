#include "HIR/render.h"
#include "hir_internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HIRStatus render_write(const HIRRenderWriter *writer, const char *bytes,
                              size_t size) {
  if (!writer || !writer->write || (!bytes && size != 0u))
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  return writer->write(writer->context, bytes, size);
}

static HIRStatus render_printf(const HIRRenderWriter *writer, const char *fmt,
                               ...) {
  char stack[256];
  va_list ap;
  va_list copy;
  int n;
  char *heap = NULL;
  HIRStatus st;

  va_start(ap, fmt);
  va_copy(copy, ap);
  n = vsnprintf(stack, sizeof(stack), fmt, ap);
  va_end(ap);
  if (n < 0) {
    va_end(copy);
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  }
  if ((size_t)n < sizeof(stack)) {
    va_end(copy);
    return render_write(writer, stack, (size_t)n);
  }
  if ((size_t)n == SIZE_MAX) {
    va_end(copy);
    return HIR_GRAPH_STATUS_OVERFLOW;
  }
  heap = (char *)malloc((size_t)n + 1u);
  if (!heap) {
    va_end(copy);
    return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
  }
  if (vsnprintf(heap, (size_t)n + 1u, fmt, copy) != n) {
    va_end(copy);
    free(heap);
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  }
  va_end(copy);
  st = render_write(writer, heap, (size_t)n);
  free(heap);
  return st;
}

static const char *sort_name(HIRPortSort sort) {
  switch (sort) {
  case HIR_GRAPH_PORT_VALUE:
    return "val";
  case HIR_GRAPH_PORT_STATE:
    return "state";
  case HIR_GRAPH_PORT_CAPABILITY:
    return "cap";
  case HIR_GRAPH_PORT_LOAN:
    return "loan";
  case HIR_GRAPH_PORT_EFFECT:
    return "fx";
  case HIR_GRAPH_PORT_RESUMPTION:
    return "resume";
  case HIR_GRAPH_PORT_PROOF:
    return "proof";
  }
  return "?";
}

static const char *polarity_name(HIRPolarity polarity) {
  return polarity == HIR_GRAPH_PORT_IN ? "in" : "out";
}

static const char *multiplicity_name(HIRMultiplicity multiplicity) {
  switch (multiplicity) {
  case HIR_GRAPH_MULT_UNRESTRICTED:
    return "unrestricted";
  case HIR_GRAPH_MULT_AFFINE:
    return "affine";
  case HIR_GRAPH_MULT_LINEAR:
    return "linear";
  }
  return "?";
}

static const char *phase_name(HIRPhase phase) {
  return phase == HIR_GRAPH_PHASE_RUNTIME ? "runtime" : "erased";
}

static const char *port_name(const HIRGraph *graph,
                             const HIRSchemaRegistry *registry, HIRPortId port,
                             char *scratch, size_t scratch_size) {
  const HIRPort *p;
  if (!graph || port >= graph->port_count || !scratch || scratch_size == 0u)
    return "?";
  p = &graph->ports[port];
  if (p->owner_kind == HIR_GRAPH_OWNER_NODE && p->owner < graph->node_count) {
    const HIRNode *node = &graph->nodes[p->owner];
    const HIRSchemaOwned *schema = hir_schema_lookup(registry, node->schema);
    if (schema && p->ordinal < schema->port_count)
      return schema->ports[p->ordinal].name;
  }
  if (p->boundary_kind == HIR_GRAPH_BOUNDARY_IMPORT) {
    (void)snprintf(scratch, scratch_size, "import%u", p->ordinal);
    return scratch;
  }
  if (p->boundary_kind == HIR_GRAPH_BOUNDARY_EXIT) {
    (void)snprintf(scratch, scratch_size, "exit%u", p->ordinal);
    return scratch;
  }
  (void)snprintf(scratch, scratch_size, "port%u", p->ordinal);
  return scratch;
}

static HIRStatus render_hash(const HIRRenderWriter *writer,
                             const uint8_t hash[HIR_GRAPH_SHA256_SIZE]) {
  static const char hex[] = "0123456789abcdef";
  char out[HIR_GRAPH_SHA256_SIZE * 2u];
  for (size_t i = 0; i < HIR_GRAPH_SHA256_SIZE; ++i) {
    out[i * 2u] = hex[hash[i] >> 4];
    out[i * 2u + 1u] = hex[hash[i] & 15u];
  }
  return render_write(writer, out, sizeof(out));
}

static HIRStatus verify_for_render(const HIRGraph *graph,
                                   const HIRSchemaRegistry *registry,
                                   HIRVerifyError *verify_error) {
  HIRVerifyError local;
  if (!verify_error)
    verify_error = &local;
  memset(verify_error, 0, sizeof(*verify_error));
  return hir_verify(graph, registry, verify_error)
             ? HIR_GRAPH_STATUS_OK
             : HIR_GRAPH_STATUS_VERIFY_FAILED;
}

HIRStatus hir_render_text(const HIRGraph *graph,
                          const HIRSchemaRegistry *registry,
                          const HIRRenderWriter *writer,
                          HIRVerifyError *verify_error) {
  HIRStatus st;
  if (!graph || !registry || !writer || !writer->write)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  st = verify_for_render(graph, registry, verify_error);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;

  st = render_write(
      writer, "hir-graph-v0.7 exact=", sizeof("hir-graph-v0.7 exact=") - 1u);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = render_hash(writer, graph->exact_hash);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = render_printf(writer, " regions=%u nodes=%u ports=%u edges=%u\n",
                     graph->region_count, graph->node_count, graph->port_count,
                     graph->edge_count);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;

  for (uint32_t r = 0; r < graph->region_count; ++r) {
    const HIRRegion *region = &graph->regions[r];
    st = render_printf(
        writer, "region r%u kind=%u parent=%s owner=%s role=%llu\n", r,
        region->kind, region->parent == HIR_GRAPH_REGION_INVALID ? "-" : "set",
        region->owner_node == HIR_GRAPH_NODE_INVALID ? "-" : "set",
        (unsigned long long)region->owner_role);
    if (st != HIR_GRAPH_STATUS_OK)
      return st;
    if (region->parent != HIR_GRAPH_REGION_INVALID) {
      st = render_printf(writer, "  parent-id=r%u owner-id=n%u\n",
                         region->parent, region->owner_node);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }

    /* Caches are explicitly outside the TCB; render from arenas directly. */
    for (uint32_t nid = 0; nid < graph->node_count; ++nid) {
      const HIRNode *node = &graph->nodes[nid];
      const HIRSchemaOwned *schema;
      if (node->region != r)
        continue;
      schema = hir_schema_lookup(registry, node->schema);
      st = render_printf(writer, "  node n%u schema=%s\n", nid,
                         schema ? schema->name : "<invalid>");
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      if (graph->sources && graph->sources[nid].present) {
        const HIRSourceIdentity *source = &graph->sources[nid].value;
        st = render_printf(writer,
                           "    source module=%llu typed=%llu range=%u..%u\n",
                           (unsigned long long)source->module_fingerprint,
                           (unsigned long long)source->typed_core_fingerprint,
                           source->source_begin, source->source_end);
        if (st != HIR_GRAPH_STATUS_OK)
          return st;
      }
      for (uint32_t p = 0; p < node->port_count; ++p) {
        HIRPortId pid = node->first_port + p;
        const HIRPort *port = &graph->ports[pid];
        char scratch[32];
        const char *name =
            port_name(graph, registry, pid, scratch, sizeof(scratch));
        st = render_printf(
            writer, "    port p%u %s %s.%s payload=%llu mult=%s phase=%s\n",
            pid, polarity_name(port->polarity), sort_name(port->type.sort),
            name, (unsigned long long)port->type.payload,
            multiplicity_name(port->type.multiplicity),
            phase_name(port->type.phase));
        if (st != HIR_GRAPH_STATUS_OK)
          return st;
      }
    }

    for (uint32_t pid = 0; pid < graph->port_count; ++pid) {
      const HIRPort *port = &graph->ports[pid];
      char scratch[32];
      const char *name;
      if (port->owner_kind != HIR_GRAPH_OWNER_REGION || port->region != r)
        continue;
      name = port_name(graph, registry, pid, scratch, sizeof(scratch));
      st = render_printf(
          writer, "  boundary p%u %s %s.%s payload=%llu mult=%s phase=%s\n",
          pid, polarity_name(port->polarity), sort_name(port->type.sort), name,
          (unsigned long long)port->type.payload,
          multiplicity_name(port->type.multiplicity),
          phase_name(port->type.phase));
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }

    for (uint32_t xid = 0; xid < graph->exit_count; ++xid) {
      const HIRExit *exit = &graph->exits[xid];
      if (exit->region != r)
        continue;
      st = render_printf(writer, "  exit x%u role=%llu ports=%u..%u\n", xid,
                         (unsigned long long)exit->role, exit->first_port,
                         exit->first_port + exit->port_count);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }

    for (uint32_t eid = 0; eid < graph->edge_count; ++eid) {
      const HIREdge *edge = &graph->edges[eid];
      if (edge->region != r)
        continue;
      st = render_printf(writer, "  edge e%u p%u ->", eid, edge->source);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      for (uint32_t t = 0; t < edge->target_count; ++t) {
        st = render_printf(writer, "%s p%u", t ? "," : "",
                           graph->edge_targets[edge->first_target + t]);
        if (st != HIR_GRAPH_STATUS_OK)
          return st;
      }
      st =
          render_printf(writer, " role=%llu\n", (unsigned long long)edge->role);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }
  }

  for (uint32_t i = 0; i < graph->binding_count; ++i) {
    const HIRBoundaryBinding *b = &graph->bindings[i];
    st =
        render_printf(writer, "binding b%u %s n%u:p%u <-> r%u:p%u role=%llu\n",
                      i, b->kind == HIR_GRAPH_BIND_IMPORT ? "import" : "export",
                      b->parent_node, b->parent_port, b->child_region,
                      b->child_port, (unsigned long long)b->child_role);
    if (st != HIR_GRAPH_STATUS_OK)
      return st;
  }
  return HIR_GRAPH_STATUS_OK;
}

static HIRStatus dot_escaped(const HIRRenderWriter *writer, const char *s) {
  if (!s)
    return render_write(writer, "?", sizeof("?") - 1u);
  for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
    char c = (char)*p;
    if (c == '"' || c == '\\') {
      HIRStatus st = render_write(writer, "\\", sizeof("\\") - 1u);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }
    if (c == '\n' || c == '\r')
      c = ' ';
    {
      HIRStatus st = render_write(writer, &c, 1u);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }
  }
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_render_dot(const HIRGraph *graph,
                         const HIRSchemaRegistry *registry,
                         const HIRRenderWriter *writer,
                         HIRVerifyError *verify_error) {
  HIRStatus st;
  if (!graph || !registry || !writer || !writer->write)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  st = verify_for_render(graph, registry, verify_error);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = render_write(writer, "digraph HIRGraph {\n  rankdir=LR;\n",
                    sizeof("digraph HIRGraph {\n  rankdir=LR;\n") - 1u);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;

  for (uint32_t n = 0; n < graph->node_count; ++n) {
    const HIRNode *node = &graph->nodes[n];
    const HIRSchemaOwned *schema = hir_schema_lookup(registry, node->schema);
    st = render_printf(writer, "  n%u [shape=box,label=\"n%u ", n, n);
    if (st != HIR_GRAPH_STATUS_OK)
      return st;
    st = dot_escaped(writer, schema ? schema->name : "<invalid>");
    if (st != HIR_GRAPH_STATUS_OK)
      return st;
    st = render_printf(writer, "\\nr%u\"];\n", node->region);
    if (st != HIR_GRAPH_STATUS_OK)
      return st;
  }

  for (uint32_t p = 0; p < graph->port_count; ++p) {
    const HIRPort *port = &graph->ports[p];
    if (port->owner_kind == HIR_GRAPH_OWNER_REGION) {
      char scratch[32];
      const char *name =
          port_name(graph, registry, p, scratch, sizeof(scratch));
      st = render_printf(writer, "  p%u [shape=ellipse,label=\"p%u ", p, p);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      st = dot_escaped(writer, name);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      st = render_printf(writer, "\\nr%u\"];\n", port->region);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }
  }

  for (uint32_t e = 0; e < graph->edge_count; ++e) {
    const HIREdge *edge = &graph->edges[e];
    const HIRPort *source = &graph->ports[edge->source];
    for (uint32_t t = 0; t < edge->target_count; ++t) {
      HIRPortId tid = graph->edge_targets[edge->first_target + t];
      const HIRPort *target = &graph->ports[tid];
      const char *src_prefix =
          source->owner_kind == HIR_GRAPH_OWNER_NODE ? "n" : "p";
      const char *dst_prefix =
          target->owner_kind == HIR_GRAPH_OWNER_NODE ? "n" : "p";
      uint32_t src_id = source->owner_kind == HIR_GRAPH_OWNER_NODE
                            ? source->owner
                            : edge->source;
      uint32_t dst_id =
          target->owner_kind == HIR_GRAPH_OWNER_NODE ? target->owner : tid;
      char src_name_buf[32], dst_name_buf[32];
      const char *src_name = port_name(graph, registry, edge->source,
                                       src_name_buf, sizeof(src_name_buf));
      const char *dst_name =
          port_name(graph, registry, tid, dst_name_buf, sizeof(dst_name_buf));
      st = render_printf(writer, "  %s%u -> %s%u [label=\"e%u ", src_prefix,
                         src_id, dst_prefix, dst_id, e);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      st = dot_escaped(writer, src_name);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      st = render_write(writer, " -> ", sizeof(" -> ") - 1u);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      st = dot_escaped(writer, dst_name);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
      st = render_write(writer, "\"];\n", sizeof("\"];\n") - 1u);
      if (st != HIR_GRAPH_STATUS_OK)
        return st;
    }
  }
  for (uint32_t b = 0; b < graph->binding_count; ++b) {
    const HIRBoundaryBinding *binding = &graph->bindings[b];
    const HIRPort *child = &graph->ports[binding->child_port];
    st = render_printf(
        writer, "  n%u -> p%u [style=dashed,label=\"%s role=%llu\"];\n",
        binding->parent_node, binding->child_port,
        binding->kind == HIR_GRAPH_BIND_IMPORT ? "import" : "export",
        (unsigned long long)binding->child_role);
    if (st != HIR_GRAPH_STATUS_OK)
      return st;
    (void)child;
  }
  return render_write(writer, "}\n", sizeof("}\n") - 1u);
}
