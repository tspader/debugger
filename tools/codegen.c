#define SP_IMPLEMENTATION
#include "sp.h"
#include "sp_template.h"
#include "jtd.h"

typedef enum {
  CG_FIELD_STR,
  CG_FIELD_U32,
  CG_FIELD_BOOL,
  CG_FIELD_STR_ARRAY,
  CG_FIELD_OBJECT_ARRAY,
} cg_field_kind_t;

typedef struct {
  sp_str_t key;
  cg_field_kind_t kind;
  sp_str_t object;
} cg_field_t;

typedef struct {
  sp_str_t name;
  sp_da(cg_field_t) fields;
} cg_type_t;

typedef struct {
  sp_mem_t mem;
  sp_str_t root_name;
  sp_da(cg_type_t) types;
  sp_da(sp_str_t) arrays;
  sp_template_registry_t* reg;
  sp_io_writer_t* io;
} cg_t;

static void cg_die(const c8* message, sp_str_t detail) {
  sp_log_err("{}: {}", sp_fmt_cstr(message), sp_fmt_str(detail));
  sp_sys_exit(1);
}

static sp_str_t undecorated(cg_t* cg, sp_str_t name) {
  if (sp_str_empty(name)) return cg->root_name;
  return sp_fmt(cg->mem, "{}_{}", sp_fmt_str(cg->root_name), sp_fmt_str(name)).value;
}

static sp_str_t struct_type(cg_t* cg, sp_str_t name) {
  return sp_fmt(cg->mem, "{}_t", sp_fmt_str(undecorated(cg, name))).value;
}

static void track_array(cg_t* cg, sp_str_t object) {
  sp_da_for(cg->arrays, it) {
    if (sp_str_equal(cg->arrays[it], object)) return;
  }
  sp_da_push(cg->arrays, object);
}

static cg_field_t extract_field(cg_t* cg, jtd_property_t* property) {
  cg_field_t field = { .key = property->key };
  jtd_schema_t* schema = property->schema;

  if (schema->form == JTD_FORM_TYPE && schema->as.type == JTD_TYPE_STRING) {
    field.kind = CG_FIELD_STR;
    return field;
  }
  if (schema->form == JTD_FORM_TYPE && schema->as.type == JTD_TYPE_UINT32) {
    field.kind = CG_FIELD_U32;
    return field;
  }
  if (schema->form == JTD_FORM_TYPE && schema->as.type == JTD_TYPE_BOOLEAN) {
    field.kind = CG_FIELD_BOOL;
    return field;
  }
  if (schema->form == JTD_FORM_ELEMENTS) {
    jtd_schema_t* element = schema->as.elements.schema;
    if (element->form == JTD_FORM_TYPE && element->as.type == JTD_TYPE_STRING) {
      field.kind = CG_FIELD_STR_ARRAY;
      return field;
    }
    if (element->form == JTD_FORM_REF) {
      field.kind = CG_FIELD_OBJECT_ARRAY;
      field.object = element->as.ref.name;
      return field;
    }
  }

  cg_die("unsupported schema for property", property->key);
  return field;
}

static cg_type_t extract_type(cg_t* cg, sp_str_t name, jtd_schema_t* schema) {
  if (schema->form != JTD_FORM_PROPERTIES) {
    cg_die("schema is not a properties form", name);
  }

  cg_type_t type = {
    .name = name,
    .fields = sp_da_new(cg->mem, cg_field_t),
  };
  sp_da_for(schema->as.properties.all, it) {
    cg_field_t field = extract_field(cg, &schema->as.properties.all[it]);
    if (field.kind == CG_FIELD_OBJECT_ARRAY) {
      track_array(cg, field.object);
    }
    sp_da_push(type.fields, field);
  }
  return type;
}

static sp_str_t field_type(cg_t* cg, cg_field_t* field) {
  switch (field->kind) {
    case CG_FIELD_STR:          return sp_str_lit("sp_str_t");
    case CG_FIELD_U32:          return sp_str_lit("u32");
    case CG_FIELD_BOOL:         return sp_str_lit("bool");
    case CG_FIELD_STR_ARRAY:    return sp_str_lit("sp_da(sp_str_t)");
    case CG_FIELD_OBJECT_ARRAY: return sp_fmt(cg->mem, "sp_da({})", sp_fmt_str(struct_type(cg, field->object))).value;
  }
  return sp_str_lit("");
}

static void field_templates(cg_field_t* field, sp_str_t* read, sp_str_t* write) {
  switch (field->kind) {
    case CG_FIELD_STR: {
      *read = sp_str_lit("read/str");
      *write = sp_str_lit("write/str");
    } break;
    case CG_FIELD_U32: {
      *read = sp_str_lit("read/u32");
      *write = sp_str_lit("write/u32");
    } break;
    case CG_FIELD_BOOL: {
      *read = sp_str_lit("read/bool");
      *write = sp_str_lit("write/bool");
    } break;
    case CG_FIELD_STR_ARRAY: {
      *read = sp_str_lit("read/str_array");
      *write = sp_str_lit("write/str_array");
    } break;
    case CG_FIELD_OBJECT_ARRAY: {
      *read = sp_str_lit("read/object_array");
      *write = sp_str_lit("write/object_array");
    } break;
  }
}

static void render(cg_t* cg, const c8* name, sp_template_scope_t* scope) {
  sp_str_t source = sp_zero;
  if (!sp_template_get(cg->reg, sp_cstr_as_str(name), &source)) {
    cg_die("missing template", sp_cstr_as_str(name));
  }
  sp_template_err_t err = sp_template_render(cg->io, source, scope, cg->reg);
  if (err) {
    cg_die("failed to render template", sp_cstr_as_str(name));
  }
}

static sp_template_scope_t* root_scope(cg_t* cg) {
  sp_template_scope_t* scope = sp_template_scope_create(cg->mem);
  sp_template_set(scope, sp_str_lit("root_name"), cg->root_name);
  sp_template_set(scope, sp_str_lit("guard"), sp_str_to_upper(cg->mem, cg->root_name));
  return scope;
}

static sp_template_scope_t* type_scope(cg_t* cg, cg_type_t* type) {
  sp_template_scope_t* scope = root_scope(cg);
  sp_template_set(scope, sp_str_lit("name"), undecorated(cg, type->name));
  sp_template_set(scope, sp_str_lit("type"), struct_type(cg, type->name));
  return scope;
}

static void render_struct(cg_t* cg, cg_type_t* type) {
  sp_template_scope_t* scope = type_scope(cg, type);
  sp_da_for(type->fields, it) {
    cg_field_t* field = &type->fields[it];
    sp_template_scope_t* child = sp_template_push(scope, sp_str_lit("fields"));
    sp_template_set(child, sp_str_lit("type"), field_type(cg, field));
    sp_template_set(child, sp_str_lit("name"), field->key);
  }
  render(cg, "struct", scope);
}

static void render_object(cg_t* cg, cg_type_t* type, const c8* tmpl) {
  sp_template_scope_t* scope = type_scope(cg, type);
  sp_da_for(type->fields, it) {
    cg_field_t* field = &type->fields[it];
    sp_template_scope_t* child = sp_template_push(scope, sp_str_lit("fields"));
    sp_template_set(child, sp_str_lit("key"), field->key);
    if (field->kind == CG_FIELD_OBJECT_ARRAY) {
      sp_template_set(child, sp_str_lit("object"), undecorated(cg, field->object));
    }

    sp_str_t read = sp_zero;
    sp_str_t write = sp_zero;
    field_templates(field, &read, &write);
    sp_template_set(child, sp_str_lit("read"), read);
    sp_template_set(child, sp_str_lit("write"), write);
  }
  render(cg, tmpl, scope);
}

static void render_decls(cg_t* cg) {
  render(cg, "header", root_scope(cg));
  sp_da_for(cg->types, it) {
    render_struct(cg, &cg->types[it]);
  }
  render(cg, "root_decl", root_scope(cg));
}

static void render_impl(cg_t* cg) {
  render(cg, "source", root_scope(cg));

  sp_template_scope_t* objects = root_scope(cg);
  sp_da_for(cg->types, it) {
    sp_template_scope_t* child = sp_template_push(objects, sp_str_lit("objects"));
    sp_template_set(child, sp_str_lit("name"), undecorated(cg, cg->types[it].name));
    sp_template_set(child, sp_str_lit("type"), struct_type(cg, cg->types[it].name));
  }
  render(cg, "forward", objects);

  sp_da_for(cg->arrays, it) {
    sp_template_scope_t* scope = root_scope(cg);
    sp_template_set(scope, sp_str_lit("object"), undecorated(cg, cg->arrays[it]));
    sp_template_set(scope, sp_str_lit("type"), struct_type(cg, cg->arrays[it]));
    render(cg, "read/array", scope);
  }

  sp_da_for(cg->types, it) {
    render_object(cg, &cg->types[it], "read");
    render_object(cg, &cg->types[it], "write");
  }

  render(cg, "root_read", root_scope(cg));
  render(cg, "root_write", root_scope(cg));
}

static void render_file(cg_t* cg, sp_str_t path, void (*fn)(cg_t* cg)) {
  sp_io_dyn_mem_writer_t sink;
  sp_io_dyn_mem_writer_init(cg->mem, &sink);
  cg->io = &sink.base;
  fn(cg);
  if (sp_fs_create_file_str(path, sp_io_dyn_mem_writer_as_str(&sink))) {
    cg_die("could not write", path);
  }
  sp_log("wrote {}", sp_fmt_str(path));
}

s32 run(s32 num_args, const c8** args) {
  if (num_args != 4) {
    sp_log_err("usage: codegen <schema.jtd.json> <templates> <out_dir>");
    return 1;
  }

  cg_t cg = {
    .mem = sp_mem_heap_as_allocator(sp_mem_heap_new()),
  };
  cg.types = sp_da_new(cg.mem, cg_type_t);
  cg.arrays = sp_da_new(cg.mem, sp_str_t);

  sp_str_t schema = sp_cstr_as_str(args[1]);
  sp_str_t templates = sp_cstr_as_str(args[2]);
  sp_str_t out = sp_cstr_as_str(args[3]);
  cg.root_name = sp_str_strip_right(sp_fs_get_name(schema), sp_str_lit(".jtd.json"));

  cg.reg = sp_template_registry_create(cg.mem);
  if (sp_template_load_dir(cg.reg, templates)) {
    cg_die("could not load templates from", templates);
  }

  jtd_result_t jtd = sp_zero;
  jtd_err_t err = jtd_parse_file(cg.mem, schema, &jtd);
  if (err || !jtd.ok) {
    cg_die("bad schema", jtd_diagnostic_message(cg.mem, &jtd.diag));
  }

  sp_da_for(jtd.definitions, it) {
    sp_da_push(cg.types, extract_type(&cg, jtd.definitions[it].name, jtd.definitions[it].schema));
  }
  sp_da_push(cg.types, extract_type(&cg, sp_str_lit(""), jtd.root));

  sp_fs_create_dir(out);
  render_file(&cg, sp_fs_join_path(cg.mem, out, sp_fmt(cg.mem, "{}.gen.h", sp_fmt_str(cg.root_name)).value), render_decls);
  render_file(&cg, sp_fs_join_path(cg.mem, out, sp_fmt(cg.mem, "{}.gen.c", sp_fmt_str(cg.root_name)).value), render_impl);
  return 0;
}
SP_MAIN(run)
