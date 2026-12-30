/* A compilation owns one instance of each used unit. Only interface names
 * enter a consumer's scope. All instances share the entry's host descriptor. */
typedef struct ScriptUnit {
  Text name, init, fini;
  Binding *first, *stop;
  int ready;
  struct ScriptUnit *next, *previous, *following;
} ScriptUnit;

typedef struct {
  Binding *globals;
  ScriptUnit *all, *first, *last;
} UnitGraph;

static void unit_body(Parser *p, UnitGraph *graph, ScriptUnit *unit, int root);

static Source *unit_source(Parser *p, PsToken *token, Text file) {
  Text from = token->source->path;
  Text slash = strrchr(from, '/');
  Text dir = slash ? source_text(p->src->arena, from, slash - from + 1) : "";
  Text spelling = source_text(p->src->arena, token->source->text + token->start,
                              token->end - token->start);
  Text path = NULL;
  FILE *f = NULL;
  if (file) {
    path = *file == '/' ? file : fmt(p, "%s%s", dir, file);
    f = fopen(path, "rb");
  } else {
    Text suffixes[] = {".ps", ".pas", ".script"};
    for (unsigned i = 0; !f && i < 3; ++i) {
      path = fmt(p, "%s%s%s", dir, spelling, suffixes[i]);
      f = fopen(path, "rb");
      if (!f && !eq(spelling, token->text)) {
        path = fmt(p, "%s%s%s", dir, token->text, suffixes[i]);
        f = fopen(path, "rb");
      }
    }
  }
  if (!f) {
    fail(p, fmt(p, "cannot open unit %s", token->text));
  }
  long len;
  if (fseek(f, 0, SEEK_END) || (len = ftell(f)) < 0 || (uintmax_t)len >= SIZE_MAX ||
      fseek(f, 0, SEEK_SET)) {
    fclose(f);
    fail(p, "cannot size unit");
  }
  char *bytes = source_alloc(p->src->arena, (size_t)len + 1);
  size_t n = fread(bytes, 1, (size_t)len, f);
  if (fclose(f) || n != (size_t)len) {
    fail(p, "cannot read unit");
  }
  Source *s = source_alloc(p->src->arena, sizeof *s);
  *s = (Source){.path = path, .text = bytes, .length = n, .arena = p->src->arena};
  return s;
}

static void uses_clause(Parser *p, UnitGraph *graph) {
  if (!take(p, "uses")) {
    return;
  }
  do {
    PsToken *token = p->tok;
    Text n = name(p), file = NULL;
    if (take(p, "in")) {
      if (p->tok->kind != TOK_STRING || strlen(p->tok->text) != p->tok->text_length) {
        fail(p, "expected unit filename");
      }
      file = p->tok++->text;
    }
    /* Intrinsics and host namespaces are already available in this parser. */
    if (!file &&
        (eq(n, "system") || eq(n, "sysutils") || eq(n, "classes") || eq(n, "math"))) {
      continue;
    }
    int host = 0;
    for (PsBinding *d = p->bindings; d; d = d->next) {
      if (d->module && !strncmp(d->name, n, strlen(n)) && d->name[strlen(n)] == '.') {
        host = 1;
      }
    }
    if (!file && host) {
      continue;
    }
    ScriptUnit *u = graph->all;
    while (u && !eq(u->name, n)) {
      u = u->next;
    }
    if (!u) {
      enter(p);
      PsToken *saved = p->tok;
      Binding *names = p->names;
      struct FlowLabel *labels = p->labels;
      p->labels = NULL;
      p->names = graph->globals;
      size_t count;
      p->tok = ps_lex(unit_source(p, token, file), &count);
      need(p, "unit");
      if (!eq(name(p), n)) {
        fail(p, "unit name mismatch");
      }
      u = source_alloc(p->src->arena, sizeof *u);
      u->name = n;
      unit_body(p, graph, u, 0);
      if (p->tok->kind != TOK_END) {
        fail(p, "unexpected text after unit");
      }
      p->tok = saved;
      p->names = names;
      p->labels = labels;
      p->depth--;
    }
    if (!u->ready) {
      fail(p, fmt(p, "circular unit reference %s", n));
    }
    for (Binding *b = u->first; b != u->stop; b = b->outer) {
      Binding *alias = source_alloc(p->src->arena, sizeof *alias);
      *alias = *b;
      alias->exported = 0;
      alias->outer = p->names;
      p->names = alias;
    }
  } while (take(p, ","));
  need(p, ";");
}

static void module_declarations(Parser *p) {
  declarations(p);
  while (method_implementation(p) || at(p, "function") || at(p, "procedure")) {
    if (method_implementation(p)) {
      implement_method(p);
    } else {
      routine(p);
    }
    declarations(p);
  }
  if (p->interface_section) {
    return;
  }
  if (take(p, "exports")) {
    do {
      Binding *b = find(p, name(p));
      if (!b || !b->routine) {
        fail(p, "expected routine to export");
      }
      b->exported = 1;
    } while (take(p, ","));
    need(p, ";");
  }
  for (Binding *b = p->names; b; b = b->outer) {
    if (b->forward) {
      fail(p, fmt(p, "unresolved forward declaration %s", b->name));
    }
  }
}

static void unit_body(Parser *p, UnitGraph *graph, ScriptUnit *unit, int root) {
  unit->next = graph->all;
  graph->all = unit;
  need(p, ";");
  need(p, "interface");
  uses_clause(p, graph);
  unit->stop = p->names;
  p->interface_section = 1;
  module_declarations(p);
  p->interface_section = 0;
  unit->first = p->names;
  if (root) {
    for (Binding *b = unit->first; b != unit->stop; b = b->outer) {
      if (b->routine) {
        b->exported = 1;
      }
    }
  }
  need(p, "implementation");
  uses_clause(p, graph);
  module_declarations(p);
  unit->init = fmt(p, "$init%u", ++p->serial);
  emit(p, fmt(p, "function %s():void{", unit->init));
  if (take(p, "begin")) {
    sequence(p, "end");
  } else {
    if (take(p, "initialization")) {
      while (!at(p, "end") && !at(p, "finalization")) {
        if (take(p, ";")) {
          continue;
        }
        statement(p);
        if (!at(p, "end") && !at(p, "finalization")) {
          need(p, ";");
        }
      }
    }
    if (take(p, "finalization")) {
      unit->fini = fmt(p, "$fini%u", ++p->serial);
      emit(p, fmt(p, "}\nfunction %s():void{", unit->fini));
      sequence(p, "end");
    } else {
      need(p, "end");
    }
  }
  emit(p, "}\n");
  need(p, ".");
  unit->ready = 1;
  unit->previous = graph->last;
  if (graph->last) {
    graph->last->following = unit;
  } else {
    graph->first = unit;
  }
  graph->last = unit;
}

static int compilation_unit(Parser *p) {
  UnitGraph graph = {.globals = p->names};
  ScriptUnit root = {0};
  int main_body = 0;
  if (take(p, "unit")) {
    root.name = name(p);
    unit_body(p, &graph, &root, 1);
  } else {
    if (take(p, "program") || take(p, "library")) {
      name(p);
      need(p, ";");
    }
    uses_clause(p, &graph);
    module_declarations(p);
    main_body = take(p, "begin");
    if (main_body) {
      emit(p, "function $main():void{\n");
      sequence(p, "end");
      emit(p, "}\n");
      if (!take(p, ".")) {
        take(p, ";");
      }
    }
  }
  /* Nest cleanups after successful initialization, in dependency order. */
  if (graph.first) {
    emit(p, "function $start():void{");
    for (ScriptUnit *u = graph.first; u; u = u->following) {
      emit(p, fmt(p, "%s();", u->init));
      if (u->fini) {
        emit(p, "try{");
      }
    }
  }
  if (main_body) {
    emit(p, "$main();\n");
  }
  if (graph.first) {
    for (ScriptUnit *u = graph.last; u; u = u->previous) {
      if (u->fini) {
        emit(p, fmt(p, "}finally{%s();}", u->fini));
      }
    }
    emit(p, "}\n$start();\n");
  }
  return main_body || root.name;
}
