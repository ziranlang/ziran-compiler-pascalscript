/* Classes keep a distinct layout and method table. Fields are ordinary Pascal
 * cells. A virtual slot is shared by all overrides of its first declaration. */
typedef struct Member Member;
typedef struct PsClass PsClass;

enum { FIELD, METHOD, CTOR, DTOR, PROPERTY };

enum { PRIVATE, PROTECTED, PUBLIC };

struct Member {
  Binding binding;
  PsClass *owner;
  Member *next;
  Text slot, reader, writer;
  int kind, visibility, implemented, virtual_method;
};

struct PsClass {
  Kind type;
  PsClass *base, *next;
  Member *members;
  unsigned id;
};

static Member *member(PsClass *c, Text n) {
  for (; c; c = c->base) {
    for (Member *m = c->members; m; m = m->next) {
      if (eq(m->binding.name, n)) {
        return m;
      }
    }
  }
  return NULL;
}

/* Method locals take precedence over the receiver, then unit globals. */
static int implicit_member(Parser *p, Text n) {
  if (!p->owner || !member(p->owner, n)) {
    return 0;
  }
  for (Binding *b = p->names; b != p->scope; b = b->outer) {
    if (eq(b->name, n)) {
      return 0;
    }
  }
  return 1;
}

static Member *add_member(Parser *p, PsClass *c, Text n, int kind, int visibility) {
  Member *prev = member(c, n);
  if (prev && prev->owner == c) {
    fail(p, "duplicate class member");
  }
  Member *m = source_alloc(p->src->arena, sizeof *m);
  m->binding.name = n;
  m->binding.id = fmt(p, "$method%u", ++p->serial);
  m->slot = fmt(p, "m%u", p->serial);
  m->kind = kind;
  m->owner = c;
  m->visibility = visibility;
  m->next = c->members;
  c->members = m;
  return m;
}

static void accessible(Parser *p, Member *m) {
  if (m->visibility == PUBLIC || m->owner == p->owner) {
    return;
  }
  if (m->visibility == PROTECTED && p->owner &&
      compatible_reference(&m->owner->type, &p->owner->type)) {
    return;
  }
  fail(p, fmt(p, "inaccessible class member %s", m->binding.name));
}

static PsClass *class_name(Parser *p) {
  Binding *b = find(p, name(p));
  if (!b || !b->alias || !b->type || !b->type->object) {
    fail(p, "expected class type");
  }
  return b->type->object;
}

static int method_implementation(Parser *p) {
  return at(p, "constructor") || at(p, "destructor") ||
         ((at(p, "procedure") || at(p, "function")) && p->tok[1].kind == TOK_NAME &&
          eq(p->tok[2].text, "."));
}

static int method_kind(Text word) {
  return eq(word, "constructor") ? CTOR : eq(word, "destructor") ? DTOR : METHOD;
}

static void class_type(Parser *p, Binding *alias) {
  PsClass *c = source_alloc(p->src->arena, sizeof *c);
  if (take(p, "(")) {
    if (!take(p, "tobject")) {
      c->base = class_name(p);
    }
    need(p, ")");
  }
  c->id = ++p->serial;
  c->type = (Kind){.name = alias->name,
                   .normalized = "any",
                   .initial = "null",
                   .object = c,
                   .base = c->base ? &c->base->type : NULL};
  alias->type = &c->type;
  c->next = p->classes;
  p->classes = c;
  int access = PUBLIC;
  while (!take(p, "end")) {
    if (take(p, "public") || take(p, "published")) {
      access = PUBLIC;
      continue;
    }
    if (take(p, "private")) {
      access = PRIVATE;
      continue;
    }
    if (take(p, "protected")) {
      access = PROTECTED;
      continue;
    }
    if (take(p, "property")) {
      Member *m = add_member(p, c, name(p), PROPERTY, access);
      need(p, ":");
      m->binding.type = type(p);
      if (take(p, "read")) {
        m->reader = name(p);
      }
      if (take(p, "write")) {
        m->writer = name(p);
      }
      if (!m->reader && !m->writer) {
        fail(p, "expected property accessor");
      }
      need(p, ";");
      continue;
    }
    if (at(p, "procedure") || at(p, "function") || at(p, "constructor") ||
        at(p, "destructor")) {
      Text word = name(p);
      Member *m = add_member(p, c, name(p), method_kind(word), access);
      Binding *scope = p->scope;
      p->scope = p->names;
      m->binding.params = parameters(p);
      p->names = p->scope;
      p->scope = scope;
      m->binding.type = &nothing;
      if (eq(word, "function")) {
        need(p, ":");
        m->binding.type = type(p);
      }
      if (m->kind == DTOR && m->binding.params) {
        fail(p, "destructor takes no parameters");
      }
      need(p, ";");
      if (take(p, "virtual")) {
        m->virtual_method = 1;
        need(p, ";");
      } else if (take(p, "override")) {
        Member *base = member(c->base, m->binding.name);
        if (!base && m->kind == DTOR && eq(m->binding.name, "destroy")) {
          m->virtual_method = 1;
        } else {
          if (!base || !base->virtual_method || base->kind != m->kind ||
              !matching_params(base->binding.params, m->binding.params) ||
              !same_type(base->binding.type, m->binding.type)) {
            fail(p, "invalid method override");
          }
          m->slot = base->slot;
          m->virtual_method = 1;
        }
        need(p, ";");
      }
      continue;
    }
    Member *stop = c->members;
    do {
      add_member(p, c, name(p), FIELD, access);
    } while (take(p, ","));
    need(p, ":");
    Kind *t = type(p);
    for (Member *m = c->members; m != stop; m = m->next) {
      m->binding.type = t;
    }
    need(p, ";");
  }
}

static Value class_member(Parser *p, Value self, Text n, int inherited) {
  PsClass *c = self.type->object;
  Member *m = member(inherited ? c->base : c, n);
  if (!m) {
    if (inherited && (eq(n, "create") || eq(n, "destroy"))) {
      if (take(p, "(")) {
        need(p, ")");
      }
      return value(&nothing, "undefined");
    }
    if (!inherited && eq(n, "free")) {
      if (take(p, "(")) {
        need(p, ")");
      }
      return value(&nothing, fmt(p, "$free%u(%s)", c->id, self.code));
    }
    fail(p, fmt(p, "unknown class member %s", n));
  }
  accessible(p, m);
  if (m->kind == PROPERTY) {
    int writing = at(p, ":=");
    Text accessor = writing ? m->writer : m->reader;
    Member *a = accessor ? member(m->owner, accessor) : NULL;
    if (!a) {
      fail(p, writing ? "property is not writable" : "property is not readable");
    }
    if (a->kind == METHOD) {
      Text target = fmt(p, "(%s).%s", self.code, a->slot);
      if (writing) {
        return (Value){.type = m->binding.type, .setter = target};
      }
      return value(m->binding.type, fmt(p, "%s()", target));
    }
    Text box = fmt(p, "(%s).%s", self.code, a->slot);
    return (Value){.type = m->binding.type,
                   .code = fmt(p, "%s.v", box),
                   .box = writing ? box : NULL};
  }
  if (m->kind == FIELD) {
    Text box = fmt(p, "(%s).%s", self.code, m->slot);
    return (Value){.type = m->binding.type, .code = fmt(p, "%s.v", box), .box = box};
  }
  Binding target = m->binding;
  if (inherited) {
    if (!at(p, "(") && m->binding.params &&
        matching_params(m->binding.params, p->method->binding.params)) {
      Text args = "";
      for (Binding *a = p->routine->params; a; a = a->next) {
        args = fmt(p, "%s,%s", args, a->id);
      }
      return value(target.type, fmt(p, "%s($self%s)", target.id, args));
    }
    return call_on(p, &target, "$self");
  }
  target.id = fmt(p, "(%s).%s", self.code, m->slot);
  return call(p, &target);
}

static Value construct(Parser *p, PsClass *c) {
  need(p, ".");
  Text n = name(p);
  Member *m = member(c, n);
  if (!m && eq(n, "create")) {
    if (take(p, "(")) {
      need(p, ")");
    }
    return value(&c->type, fmt(p, "$newClass%u()", c->id));
  }
  if (!m || m->kind != CTOR) {
    fail(p, "expected constructor");
  }
  accessible(p, m);
  Binding target = m->binding;
  target.id = fmt(p, "$newClass%u().%s", c->id, m->slot);
  target.type = &c->type;
  return call(p, &target);
}

static Value inherited_member(Parser *p) {
  if (!p->method) {
    fail(p, "inherited outside method");
  }
  Text n = p->tok->kind == TOK_NAME && !at(p, "end") && !at(p, "else")
               ? name(p)
               : p->method->binding.name;
  return class_member(p, value(&p->owner->type, "$self"), n, 1);
}
