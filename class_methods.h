static void implement_method(Parser *p) {
  Text word = name(p);
  PsClass *c = class_name(p);
  need(p, ".");
  Member *m = member(c, name(p));
  int function = eq(word, "function");
  if (!m || m->owner != c || m->implemented || m->kind != method_kind(word) ||
      function != (m->binding.type != &nothing)) {
    fail(p, "invalid method implementation");
  }
  p->scope = p->names;
  Binding body = m->binding;
  body.params = parameters(p);
  if (!matching_params(body.params, m->binding.params)) {
    fail(p, "method signature mismatch");
  }
  if (function) {
    need(p, ":");
    if (!same_type(type(p), body.type)) {
      fail(p, "method result mismatch");
    }
  }
  need(p, ";");
  p->owner = c;
  p->method = m;
  p->routine = &body;
  struct FlowLabel *outer = p->labels;
  p->labels = NULL;
  emit(p, fmt(p, "function %s($self:any", body.id));
  for (Binding *a = body.params; a; a = a->next) {
    emit(p, fmt(p, ",%s:{v:%s}", a->id, a->type->normalized));
  }
  emit(p, fmt(p, "):%s{", body.type->normalized));
  if (function) {
    p->result = declare(p, "result");
    p->result->type = body.type;
    storage(p, p->result, body.type->initial);
  }
  declarations(p);
  need(p, "begin");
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
  p->labels = outer;
  p->scope = p->routine = p->result = NULL;
  p->owner = NULL;
  p->method = NULL;
  m->implemented = 1;
}

static void validate_accessor(Parser *p, Member *m, Text n, int write) {
  if (!n) {
    return;
  }
  Member *a = member(m->owner, n);
  if (a && a->kind == FIELD && same_type(m->binding.type, a->binding.type)) {
    return;
  }
  if (a && a->kind == METHOD) {
    Binding *arg = a->binding.params;
    if (write && a->binding.type == &nothing && arg && !arg->next && !arg->reference &&
        same_type(m->binding.type, arg->type)) {
      return;
    }
    if (!write && !arg && same_type(m->binding.type, a->binding.type)) {
      return;
    }
  }
  fail(p, "invalid property accessor");
}

static void class_finish(Parser *p) {
  for (PsClass *c = p->classes; c; c = c->next) {
    emit(p, fmt(p, "function $newClass%u():any{const x:any={};", c->id));
    for (PsClass *base = c; base; base = base->base) {
      emit(p, fmt(p, "x.$is%u=true;", base->id));
      for (Member *m = base->members; m; m = m->next) {
        if (m->kind == FIELD) {
          emit(p, fmt(p, "x.%s={v:%s};", m->slot, m->binding.type->initial));
          continue;
        }
        if (m->kind == PROPERTY) {
          validate_accessor(p, m, m->reader, 0);
          validate_accessor(p, m, m->writer, 1);
          continue;
        }
        if (!m->implemented) {
          fail(p, fmt(p, "unimplemented method %s", m->binding.name));
        }
        Member *visible = member(c, m->binding.name);
        if (visible != m && eq(visible->slot, m->slot)) {
          continue;
        }
        emit(p, fmt(p, "x.%s=(", m->slot));
        for (Binding *a = m->binding.params; a; a = a->next) {
          emit(p, fmt(p, "%s%s:any", a == m->binding.params ? "" : ",", a->id));
        }
        emit(p, fmt(p, ")=>{%s%s(x", m->binding.type == &nothing ? "" : "return ",
                    m->binding.id));
        for (Binding *a = m->binding.params; a; a = a->next) {
          emit(p, fmt(p, ",%s", a->id));
        }
        emit(p, m->kind == CTOR ? ");return x;};" : ");};");
        if (m->kind == DTOR && visible == m && eq(m->binding.name, "destroy")) {
          emit(p, fmt(p, "x.$destroy=x.%s;", m->slot));
        }
      }
    }
    emit(p,
         fmt(p,
             "return x;}\nfunction $is%u(x:any):boolean{return x!==null && "
             "x.$is%u===true;} function $as%u(x:any):any{if(x!==null&&!$is%u(x))throw "
             "'invalid class cast';return x;} function $free%u(x:any):void{if(x!==null "
             "&& x.$destroy)x.$destroy();}\n",
             c->id, c->id, c->id, c->id, c->id));
  }
}
