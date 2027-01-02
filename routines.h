/* Both global routines and methods evaluate Result after pending cleanup. */
static void routine_body(Parser *p) {
  Binding *r = p->routine;
  r->proc_index = ++p->procedures;
  int function = r->type != &nothing;
  struct FlowLabel *outer_labels = p->labels;
  p->labels = NULL;
  if (function) {
    p->result = declare(p, "result");
    p->result->type = r->type;
    storage(p, p->result, r->type->initial);
  }
  declarations(p);
  need(p, "begin");
  /* Read Result after every pending finally block has completed. */
  if (function) {
    emit(p, "$exit:{");
  }
  sequence(p, "end");
  need(p, ";");
  if (function) {
    emit(p, fmt(p, "}return %s.v;", p->result->id));
  }
  emit(p, "}\n");
  p->names = p->scope;
  p->labels = outer_labels;
  p->scope = p->routine = p->result = NULL;
}

static void routine(Parser *p) {
  int function = take(p, "function");
  if (!function) {
    need(p, "procedure");
  }
  PsToken *token = p->tok;
  Text n = name(p);
  Binding *r = find(p, n);
  int completing = !p->interface_section && r && r->forward;
  if (!completing) {
    r = declare(p, n);
    r->spelling = source_text(p->src->arena, token->source->text + token->start,
                              token->end - token->start);
  }
  Binding *previous = r->params;
  Kind *result = r->type;
  p->scope = p->names;
  p->routine = r;
  int shorthand = completing && at(p, ";");
  r->params = NULL;
  r->routine = 1;

  r->params = parameters(p);
  if (shorthand) {
    if (function != (result != &nothing)) {
      fail(p, "forward signature mismatch");
    }
    r->params = previous;
    for (Binding *a = previous; a; a = a->next) {
      a->outer = p->names;
      p->names = a;
    }
  } else if (function) {
    need(p, ":");
    r->type = type(p);
  } else {
    r->type = &nothing;
  }
  need(p, ";");
  if (completing) {
    if (!matching_params(r->params, previous) || !same_type(result, r->type)) {
      fail(p, "forward signature mismatch");
    }
    r->forward = 0;
  }
  if (take(p, "export")) {
    r->exported = 1;
    need(p, ";");
  }
  Binding *external = NULL;
  if (take(p, "external")) {
    external = external_binding(p, r);
    need(p, ";");
  } else if (p->interface_section || (!completing && take(p, "forward"))) {
    if (!p->interface_section) {
      need(p, ";");
    }
    r->forward = 1;
    p->names = p->scope;
    p->scope = p->routine = NULL;
    return;
  }
  emit(p, fmt(p, "function %s(", r->id));
  for (Binding *a = r->params; a; a = a->next) {
    emit(p,
         fmt(p, "%s%s:{v:%s}", a == r->params ? "" : ",", a->id, a->type->normalized));
  }
  emit(p, fmt(p, "):%s{\n", r->type->normalized));
  if (external) {
    emit(p, fmt(p, "%s%s(", function ? "return " : "", external->id));
    for (Binding *a = r->params; a; a = a->next) {
      emit(p, fmt(p, "%s%s%s", a == r->params ? "" : ",", a->id,
                  a->reference ? "" : ".v"));
    }
    emit(p, ");}\n");
    p->names = p->scope;
    p->scope = p->routine = NULL;
    return;
  }
  routine_body(p);
}
