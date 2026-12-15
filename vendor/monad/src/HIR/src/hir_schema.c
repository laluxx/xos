#include "hir_internal.h"

static bool valid_port_shape(const HIRPortType *type) {
  return type && (unsigned)type->sort <= (unsigned)HIR_GRAPH_PORT_PROOF &&
         (unsigned)type->multiplicity <= (unsigned)HIR_GRAPH_MULT_LINEAR &&
         (unsigned)type->phase <= (unsigned)HIR_GRAPH_PHASE_ERASED;
}

uint32_t hir_schema_port_min_count(const HIRSchemaPortOwned *decl) {
  if (!decl)
    return 0u;
  return (decl->flags & HIR_GRAPH_SCHEMA_PORT_VARIADIC) ? decl->min_count : 1u;
}

uint32_t hir_schema_port_max_count(const HIRSchemaPortOwned *decl) {
  if (!decl)
    return 0u;
  return (decl->flags & HIR_GRAPH_SCHEMA_PORT_VARIADIC) ? decl->max_count : 1u;
}

bool hir_schema_port_accepts(const HIRSchemaPortOwned *decl,
                             const HIRPortType *actual) {
  if (!decl || !actual || !valid_port_shape(actual) ||
      actual->payload == HIR_GRAPH_TYPE_INVALID)
    return false;
  if (actual->sort != decl->type.sort ||
      actual->multiplicity != decl->type.multiplicity ||
      actual->phase != decl->type.phase)
    return false;
  return (decl->flags & HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD) ||
         actual->payload == decl->type.payload;
}

static bool duplicate_port_name(const HIRSchemaInstanceDesc *desc, size_t i) {
  for (size_t j = 0; j < i; ++j)
    if (strcmp(desc->ports[j].port.name, desc->ports[i].port.name) == 0)
      return true;
  return false;
}

static bool duplicate_child_role(const HIRSchemaChildRoleDecl *roles,
                                 size_t count, size_t i) {
  (void)count;
  for (size_t j = 0; j < i; ++j)
    if (roles[j].role == roles[i].role)
      return true;
  return false;
}

HIRSchemaRegistry *hir_schema_registry_create(void) {
  return (HIRSchemaRegistry *)calloc(1u, sizeof(HIRSchemaRegistry));
}

void hir_schema_registry_destroy(HIRSchemaRegistry *registry) {
  if (!registry)
    return;
  for (uint32_t i = 0; i < registry->count; ++i) {
    HIRSchemaOwned *s = &registry->schemas[i];
    free(s->name);
    for (uint32_t p = 0; p < s->port_count; ++p)
      free(s->ports[p].name);
    for (uint32_t r = 0; r < s->child_role_count; ++r)
      free(s->child_roles[r].name);
    free(s->ports);
    free(s->child_roles);
  }
  free(registry->schemas);
  memset(registry, 0, sizeof(*registry));
  free(registry);
}

HIRStatus
hir_schema_registry_add_instance_schema(HIRSchemaRegistry *registry,
                                        const HIRSchemaInstanceDesc *desc,
                                        HIRSchemaId *out_schema) {
  HIRSchemaOwned owned;
  HIRStatus st;

  if (!registry || !desc || !desc->name || !desc->name[0] || !out_schema)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (registry->frozen)
    return HIR_GRAPH_STATUS_FROZEN;
  if (desc->port_count > UINT32_MAX || desc->child_role_count > UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;
  if ((desc->port_count && !desc->ports) ||
      (desc->child_role_count && !desc->child_roles))
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;

  for (uint32_t i = 0; i < registry->count; ++i)
    if (strcmp(registry->schemas[i].name, desc->name) == 0)
      return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;

  memset(&owned, 0, sizeof(owned));
  owned.name = hir_strdup_owned(desc->name);
  if (!owned.name)
    return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
  owned.flags = desc->flags;
  owned.port_count = (uint32_t)desc->port_count;
  owned.child_role_count = (uint32_t)desc->child_role_count;

  if (owned.port_count) {
    owned.ports =
        (HIRSchemaPortOwned *)calloc(owned.port_count, sizeof(*owned.ports));
    if (!owned.ports)
      goto oom;
    for (uint32_t i = 0; i < owned.port_count; ++i) {
      const HIRSchemaPortGroupDecl *group = &desc->ports[i];
      const HIRSchemaPortDecl *src = &group->port;
      const uint32_t known_flags = HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD |
                                   HIR_GRAPH_SCHEMA_PORT_VARIADIC;
      bool variadic = (group->flags & HIR_GRAPH_SCHEMA_PORT_VARIADIC) != 0u;
      if (!src->name || !src->name[0] ||
          (unsigned)src->polarity > (unsigned)HIR_GRAPH_PORT_OUT ||
          !valid_port_shape(&src->type) || duplicate_port_name(desc, i) ||
          (group->flags & ~known_flags) != 0u ||
          (!(group->flags & HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD) &&
           src->type.payload == HIR_GRAPH_TYPE_INVALID) ||
          (variadic &&
           (group->max_count < group->min_count || group->max_count == 0u)) ||
          (!variadic && (group->min_count != 0u || group->max_count != 0u)))
        goto invalid;
      owned.ports[i].name = hir_strdup_owned(src->name);
      if (!owned.ports[i].name)
        goto oom;
      owned.ports[i].polarity = src->polarity;
      owned.ports[i].type = src->type;
      owned.ports[i].flags = group->flags;
      owned.ports[i].min_count = group->min_count;
      owned.ports[i].max_count = group->max_count;
    }
  }

  if (owned.child_role_count) {
    owned.child_roles = (HIRSchemaChildRoleOwned *)calloc(
        owned.child_role_count, sizeof(*owned.child_roles));
    if (!owned.child_roles)
      goto oom;
    for (uint32_t i = 0; i < owned.child_role_count; ++i) {
      const HIRSchemaChildRoleDecl *src = &desc->child_roles[i];
      const uint32_t known_role_flags =
          HIR_GRAPH_CHILD_ROLE_OPTIONAL | HIR_GRAPH_CHILD_ROLE_VARIADIC;
      if (!src->name || !src->name[0] ||
          (src->flags & ~known_role_flags) != 0u ||
          duplicate_child_role(desc->child_roles, desc->child_role_count, i))
        goto invalid;
      owned.child_roles[i].name = hir_strdup_owned(src->name);
      if (!owned.child_roles[i].name)
        goto oom;
      owned.child_roles[i].role = src->role;
      owned.child_roles[i].flags = src->flags;
    }
  }

  st = hir_grow_array((void **)&registry->schemas, &registry->capacity,
                      registry->count + 1u, sizeof(*registry->schemas));
  if (st != HIR_GRAPH_STATUS_OK)
    goto fail_status;

  registry->schemas[registry->count] = owned;
  *out_schema = registry->count++;
  return HIR_GRAPH_STATUS_OK;

invalid:
  st = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
  goto fail_status;
oom:
  st = HIR_GRAPH_STATUS_OUT_OF_MEMORY;
fail_status:
  free(owned.name);
  if (owned.ports) {
    for (uint32_t i = 0; i < owned.port_count; ++i)
      free(owned.ports[i].name);
  }
  if (owned.child_roles) {
    for (uint32_t i = 0; i < owned.child_role_count; ++i)
      free(owned.child_roles[i].name);
  }
  free(owned.ports);
  free(owned.child_roles);
  return st;
}

HIRStatus hir_schema_registry_add(HIRSchemaRegistry *registry,
                                  const HIRSchemaDesc *desc,
                                  HIRSchemaId *out_schema) {
  HIRSchemaPortGroupDecl *groups = NULL;
  HIRSchemaInstanceDesc extended;
  HIRStatus st;

  if (!registry || !desc || !out_schema)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (desc->port_count > UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;
  if (desc->port_count) {
    if (!desc->ports)
      return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
    groups =
        (HIRSchemaPortGroupDecl *)calloc(desc->port_count, sizeof(*groups));
    if (!groups)
      return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
    for (size_t i = 0; i < desc->port_count; ++i)
      groups[i].port = desc->ports[i];
  }
  extended.name = desc->name;
  extended.flags = desc->flags;
  extended.ports = groups;
  extended.port_count = desc->port_count;
  extended.child_roles = desc->child_roles;
  extended.child_role_count = desc->child_role_count;
  st = hir_schema_registry_add_instance_schema(registry, &extended, out_schema);
  free(groups);
  return st;
}

HIRStatus hir_schema_registry_freeze(HIRSchemaRegistry *registry) {
  if (!registry)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (registry->frozen)
    return HIR_GRAPH_STATUS_OK;
  hir_compute_registry_digest(registry);
  registry->frozen = true;
  return HIR_GRAPH_STATUS_OK;
}

bool hir_schema_registry_is_frozen(const HIRSchemaRegistry *registry) {
  return registry && registry->frozen;
}

size_t hir_schema_registry_count(const HIRSchemaRegistry *registry) {
  return registry ? registry->count : 0u;
}

const uint8_t *hir_schema_registry_digest(const HIRSchemaRegistry *registry) {
  return registry && registry->frozen ? registry->digest : NULL;
}

const HIRSchemaOwned *hir_schema_lookup(const HIRSchemaRegistry *registry,
                                        HIRSchemaId id) {
  if (!registry || id >= registry->count)
    return NULL;
  return &registry->schemas[id];
}

HIRStatus hir_schema_registry_find(const HIRSchemaRegistry *registry,
                                   const char *name, HIRSchemaId *out_schema) {
  if (!registry || !name || !name[0] || !out_schema)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  for (uint32_t i = 0; i < registry->count; ++i) {
    if (strcmp(registry->schemas[i].name, name) == 0) {
      *out_schema = i;
      return HIR_GRAPH_STATUS_OK;
    }
  }
  return HIR_GRAPH_STATUS_NOT_FOUND;
}

HIRStatus hir_schema_registry_find_port(const HIRSchemaRegistry *registry,
                                        HIRSchemaId schema,
                                        const char *port_name,
                                        uint32_t *out_ordinal) {
  const HIRSchemaOwned *owned;
  if (!registry || !port_name || !port_name[0] || !out_ordinal)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  owned = hir_schema_lookup(registry, schema);
  if (!owned)
    return HIR_GRAPH_STATUS_RANGE;
  for (uint32_t i = 0; i < owned->port_count; ++i) {
    if (strcmp(owned->ports[i].name, port_name) == 0) {
      *out_ordinal = i;
      return HIR_GRAPH_STATUS_OK;
    }
  }
  return HIR_GRAPH_STATUS_NOT_FOUND;
}

const char *hir_schema_registry_name(const HIRSchemaRegistry *registry,
                                     HIRSchemaId schema) {
  const HIRSchemaOwned *owned = hir_schema_lookup(registry, schema);
  return owned ? owned->name : NULL;
}

size_t hir_schema_registry_port_group_count(const HIRSchemaRegistry *registry,
                                            HIRSchemaId schema) {
  const HIRSchemaOwned *owned = hir_schema_lookup(registry, schema);
  return owned ? owned->port_count : 0u;
}

HIRStatus hir_schema_registry_port_group(const HIRSchemaRegistry *registry,
                                         HIRSchemaId schema,
                                         uint32_t group_ordinal,
                                         HIRSchemaPortGroupDecl *out_decl) {
  const HIRSchemaOwned *owned = hir_schema_lookup(registry, schema);
  const HIRSchemaPortOwned *port;
  if (!registry || !out_decl)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (!owned || group_ordinal >= owned->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  port = &owned->ports[group_ordinal];
  out_decl->port.name = port->name;
  out_decl->port.polarity = port->polarity;
  out_decl->port.type = port->type;
  out_decl->flags = port->flags;
  out_decl->min_count = port->min_count;
  out_decl->max_count = port->max_count;
  return HIR_GRAPH_STATUS_OK;
}
