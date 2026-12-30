/* Pascal labels belong to one routine. Targets are entries in the outer
 * statement list, so a jump can leave a loop or try but cannot enter one. */
typedef struct FlowLabel {
  Text name;
  unsigned id;
  PsToken *declaration, *definition;
  struct FlowLabel *next;
} FlowLabel;

static Text flow_name(Parser *p) {
  if (p->tok->kind == TOK_NAME) {
    return name(p);
  }
  if (p->tok->kind != TOK_NUMBER ||
      strspn(p->tok->text, "0123456789") != p->tok->text_length) {
    fail(p, "expected label name or decimal number");
  }
  Text n = p->tok++->text;
  while (*n == '0' && n[1]) {
    ++n;
  }
  return n;
}

static FlowLabel *flow_label(Parser *p, int declaring) {
  PsToken *token = p->tok;
  Text n = flow_name(p);
  for (FlowLabel *l = p->labels; l; l = l->next) {
    if (eq(l->name, n)) {
      if (declaring) {
        source_error(token->source, token->start,
                     "Pascal Script: duplicate label declaration %s", n);
      }
      return l;
    }
  }
  if (!declaring) {
    source_error(token->source, token->start, "Pascal Script: undeclared label %s", n);
  }
  FlowLabel *l = source_alloc(p->src->arena, sizeof *l);
  *l = (FlowLabel){
      .name = n, .id = ++p->serial, .declaration = token, .next = p->labels};
  p->labels = l;
  return l;
}

static void flow_declarations(Parser *p) {
  need(p, "label");
  do {
    flow_label(p, 1);
  } while (take(p, ","));
  need(p, ";");
}

static void flow_goto(Parser *p) {
  need(p, "goto");
  FlowLabel *l = flow_label(p, 0);
  if (!p->flow_id) {
    fail(p, "goto outside labeled block");
  }
  emit(p, fmt(p, "$pc%u=%u;continue $flow%u;", p->flow_id, l->id, p->flow_id));
}

/* Direct fallthrough visits each following segment once. Only goto restarts
 * dispatch. A labeled continue preserves pending finally blocks and leaves
 * ordinary Pascal break/continue bound to their original loops. */
static void flow_sequence(Parser *p, Text end) {
  unsigned id = p->flow_id = ++p->serial;
  emit(p, fmt(p, "let $pc%u=0;$flow%u:while(true){if($pc%u===0){", id, id, id));
  while (!at(p, end)) {
    if (take(p, ";")) {
      continue;
    }
    if ((p->tok->kind == TOK_NAME || p->tok->kind == TOK_NUMBER) &&
        p->tok[1].kind == TOK_OPERATOR && eq(p->tok[1].text, ":")) {
      PsToken *token = p->tok;
      FlowLabel *l = flow_label(p, 0);
      if (l->definition) {
        fail(p, fmt(p, "duplicate label definition %s", l->name));
      }
      l->definition = token;
      need(p, ":");
      emit(p, fmt(p, "$pc%u=%u;}if($pc%u===%u){", id, l->id, id, l->id));
      continue;
    }
    int controlled = at(p, "if") || at(p, "while") || at(p, "for") || at(p, "with");
    statement(p);
    if (!at(p, end) && (controlled || p->tok->kind != TOK_NAME)) {
      need(p, ";");
    }
  }
  for (FlowLabel *l = p->labels; l; l = l->next) {
    if (!l->definition) {
      source_error(l->declaration->source, l->declaration->start,
                   "Pascal Script: undefined label %s", l->name);
    }
  }
  need(p, end);
  emit(p, "}break;}\n");
  p->flow_id = 0;
  p->labels = NULL;
}
