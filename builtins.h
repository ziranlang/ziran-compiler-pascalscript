/* Included after expression and variable lookup in parser.c. Keep arguments in
 * source order and pass each exactly once, including writable string cells. */
#define PS_BUILTIN_STATEMENT 1

enum {
  PS_COPY = 1,
  PS_POS = 2,
  PS_DELETE = 4,
  PS_INSERT = 8,
  PS_ROUND = 16,
  PS_SQR = 32,
  PS_PARSE_INT = 64,
  PS_CHR = 128,
  PS_ORD_CHAR = 256,
  PS_STR_INDEX = 512,
  PS_REPEAT = 1024,
  PS_FLOAT = 2048,
  PS_EXCEPTION_TEXT = 4096,
  PS_VARIANT = 8192,
  PS_PCHAR = 16384,
  PS_VAR_ARRAY = 32768,
  PS_DISPATCH = 65536
};

static void builtin_helpers(Parser *p) {
  unsigned used = p->builtin_flags;
  if (used & PS_PCHAR) {
    emit(p, "function $cstring(s:string):string{const "
            "i=s.indexOf(String.fromCharCode(0));return i<0?s:s.slice(0,i);}");
  }
  if (used & PS_VAR_ARRAY) {
    emit(p, "function $varCell(v:any,i:number):any{if(!Array.isArray(v))throw 'variant "
            "is not an array';"
            "if(i<0||i>=v.length)throw 'variant array index out of range';return v[i];}"
            "function $varSet(x:any,i:number,v:any):void{const "
            "cell=$varCell(v,i);cell.v=x;}");
  }
  if (used & PS_DISPATCH) {
    emit(p,
         "function $invoke(d:any,set:boolean,name:string,args:{v:any}[]):any{"
         "if(d==null)throw 'Variant is null, cannot invoke';"
         "const values:any[]=[];for(let i=0;i<args.length;i++)values.push(args[i].v);"
         "return d.Invoke(set,name,values);}");
  }
  if (used & PS_EXCEPTION_TEXT) {
    emit(p, "function $errorText(code:number,param:string):string{"
            "const names=['No Error','Cannot Import '+param,'Invalid Type','Internal "
            "error','Invalid Header',"
            "'Invalid Opcode','Invalid Opcode Parameter','no Main Proc','Out of Global "
            "Vars range','Out of Proc Range',"
            "'Out Of Range','Out Of Stack Range','Type Mismatch','Unexpected End Of "
            "File','Version error','divide by Zero',"
            "'Math error','Could not call proc'+(param===''?'':' ('+param+')'),'Out of "
            "Record Fields Range',"
            "'Out Of Memory','Exception: '+param,'Null Pointer Exception','Null "
            "variant error','Interface not supported',param];"
            "return code>=0&&code<names.length?names[code]:'Unknown error';}");
  }
  if (used & PS_VARIANT) {
    emit(p, "function $varType(v:any):number{if(v===undefined)return "
            "0;if(v===null)return 1;"
            "if(Array.isArray(v))return 8204;if(typeof v==='boolean')return "
            "11;if(typeof v==='string')return 256;"
            "if(typeof v==='number')return Number.isInteger(v)?3:5;throw 'unsupported "
            "variant type';}");
  }
  if (used & PS_STR_INDEX) {
    emit(p, "function $strGet(s:string,i:number):string{if(i<1||i>s.length)throw "
            "'string index out of range';return s.charAt(i-1);}"
            "function "
            "$strSet(c:string,i:number,s:{v:string}):void{$strGet(s.v,i);if(c.length!=="
            "1)throw 'expected one character';s.v=s.v.slice(0,i-1)+c+s.v.slice(i);}");
  }
  if (used & PS_REPEAT) {
    emit(p, "function $repeat(c:string,n:number):string{let "
            "r='';while(n>0){if(n%2===1)r+=c;n=Math.floor(n/2);if(n>0)c+=c;}return r;}"
            "function $pad(s:string,n:number,c:string,left:boolean):string{const "
            "pad=$repeat(c,n-s.length);return left?pad+s:s+pad;}");
  }
  if (used & PS_FLOAT) {
    emit(p, "function $float(s:string):number{const t=s.trim();const "
            "x=Number(t);if(t.length===0||!Number.isFinite(x))throw 'invalid "
            "float';return x;}");
  }
  /* Use the same Unicode scalar range as #decimal and #$hex literals. */
  if (used & PS_CHR) {
    emit(p, "function $chr(c:number):string{"
            "if(c<0||c>1114111)throw 'character code out of range';"
            "if(c>=55296&&c<=57343)throw 'invalid Unicode scalar';"
            "return String.fromCodePoint(c);}");
  }
  if (used & PS_ORD_CHAR) {
    emit(p, "function $ordChar(s:string):number{"
            "if(s.length===0)throw 'expected one character';"
            "const c=s.codePointAt(0) as number;"
            "if(String.fromCodePoint(c)!==s)throw 'expected one character';"
            "return c;}");
  }
  if (used & PS_COPY) {
    emit(p, "function $copy(s:string,i:number,n:number):string{"
            "if(n<=0)return '';const j=Math.max(i-1,0);return s.slice(j,j+n);}");
  }
  if (used & PS_POS) {
    emit(p, "function $pos(q:string,s:string):number{return "
            "q.length===0?0:s.indexOf(q)+1;}");
  }
  if (used & PS_DELETE) {
    emit(p, "function $delete(s:{v:string},i:number,n:number):void{"
            "if(i>0&&n>0&&i<=s.v.length)s.v=s.v.slice(0,i-1)+s.v.slice(i-1+n);}");
  }
  if (used & PS_INSERT) {
    emit(p, "function $insert(q:string,s:{v:string},i:number):void{"
            "const j=Math.max(i-1,0);s.v=s.v.slice(0,j)+q+s.v.slice(j);}");
  }
  if (used & PS_ROUND) {
    emit(p, "function $round(x:number):number{const a=Math.floor(x);const f=x-a;"
            "return f<0.5||(f===0.5&&a%2===0)?a:a+1;}");
  }
  if (used & PS_SQR) {
    emit(p, "function $sqr(x:number):number{return x*x;}");
  }
  if (used & PS_PARSE_INT) {
    /* Width 0 selects unsigned wide input. The shared number representation
     * cannot distinguish adjacent integers past 2^53 - 1. Reject such input. */
    emit(p, "function $parseInt(s:string,d:number,strict:boolean,width:number):number{"
            "let i=0;while(i<s.length&&s.charCodeAt(i)<=32)i++;"
            "const neg=s.charAt(i)==='-';if(neg||s.charAt(i)==='+')i++;"
            "let base=10;if(s.charAt(i)==='$'){base=16;i++;}"
            "else if(s.slice(i,i+2).toLowerCase()==='0x'){base=16;i+=2;}"
            "let v=0;const first=i;while(i<s.length){const c=s.charCodeAt(i);"
            "const digit=c>=48&&c<=57?c-48:c>=65&&c<=70?c-55:c>=97&&c<=102?c-87:16;"
            "if(digit>=base)break;v=v*base+digit;if(v>(width===32?(neg?2147483648:"
            "2147483647):9007199254740991))"
            "break;i++;}"
            "if(i===first||i!==s.length||(width===0&&neg)){if(strict)throw 'invalid "
            "integer';return d;}"
            "return neg?-v:v;}");
  }
}

/* i integer, n numeric, s string, v writable string, o ordinal, a array or string.
 * A null result promotes numeric arguments, preserving Integer when possible. */
typedef struct {
  Text name, signature;
  Kind *result;
  Text pattern;
  unsigned helper;
} PsBuiltin;

/* Delphi TVarType tags and the RemObjects TIFException enumeration. */
static Value standard_constant(Parser *p, Text n) {
  static const struct {
    Text name;
    int code;
  } constants[] = {
      {"varempty", 0},
      {"varnull", 1},
      {"varsmallint", 2},
      {"varinteger", 3},
      {"varsingle", 4},
      {"vardouble", 5},
      {"varcurrency", 6},
      {"vardate", 7},
      {"varolestr", 8},
      {"vardispatch", 9},
      {"varerror", 10},
      {"varboolean", 11},
      {"varvariant", 12},
      {"varunknown", 13},
      {"varshortint", 16},
      {"varbyte", 17},
      {"varword", 18},
      {"varlongword", 19},
      {"varint64", 20},
      {"varstrarg", 72},
      {"varany", 257},
      {"varstring", 256},
      {"vartypemask", 4095},
      {"vararray", 8192},
      {"varbyref", 16384},
      {"varustring", 258},
      {"ernoerror", 0},
      {"ercannotimport", 1},
      {"erinvalidtype", 2},
      {"erinternalerror", 3},
      {"erinvalidheader", 4},
      {"erinvalidopcode", 5},
      {"erinvalidopcodeparameter", 6},
      {"ernomainproc", 7},
      {"eroutofglobalvarsrange", 8},
      {"eroutofprocrange", 9},
      {"eroutofrange", 10},
      {"eroutofstackrange", 11},
      {"ertypemismatch", 12},
      {"erunexpectedeof", 13},
      {"erversionerror", 14},
      {"erdividebyzero", 15},
      {"ermatherror", 16},
      {"ercouldnotcallproc", 17},
      {"eroutofrecordrange", 18},
      {"eroutofmemory", 19},
      {"erexception", 20},
      {"ernullpointerexception", 21},
      {"ernullvarianterror", 22},
      {"erinterfacenotsupported", 23},
      {"ercustomerror", 24},
  };

  for (size_t i = 0; i < sizeof constants / sizeof *constants; i++) {
    if (eq(n, constants[i].name)) {
      return value(&integer, fmt(p, "%d", constants[i].code));
    }
  }
  if (eq(n, "unassigned") || eq(n, "null")) {
    if (take(p, "(")) {
      need(p, ")");
    }
    return value(&variant, eq(n, "null") ? "null" : "undefined");
  }
  if (p->handlers && (eq(n, "exceptionproc") || eq(n, "exceptionpos"))) {
    if (take(p, "(")) {
      need(p, ")");
    }
    return value(&integer, eq(n, "exceptionproc") ? "$error.proc" : "$error.pos");
  }
  if (p->handlers && (eq(n, "exceptiontype") || eq(n, "exceptionparam"))) {
    if (take(p, "(")) {
      need(p, ")");
    }
    if (eq(n, "exceptiontype")) {
      return value(
          &integer,
          "(typeof $error==='string'?($error==='division by zero'?15:20):$error.code)");
    }
    return value(&string, "(typeof $error==='string'?$error:$error.param)");
  }
  if (eq(n, "pi")) {
    if (take(p, "(")) {
      need(p, ")");
    }
    return value(&real, "3.141592653589793");
  }
  return (Value){0};
}

static const PsBuiltin ps_builtins[] = {
    {"vararrayget", "wi", &variant, "$varCell(%s,%s).v", PS_VAR_ARRAY},
    {"vararrayset", "Viw", &nothing, "$varSet(%s,%s,%s)", PS_VAR_ARRAY},
    {"idispatchinvoke", "dbst", &variant, "$invoke(%s,%s,%s,%s)", PS_DISPATCH},
    {"exceptiontostring", "is", &string, "$errorText(%s,%s)", PS_EXCEPTION_TEXT},
    {"raiseexception", "is", &nothing, "throw {code:%s,param:%s,proc:%u,pos:%zu}", 0},
    {"varisempty", "V", &boolean, "(%s===undefined)", 0},
    {"varisclear", "V", &boolean, "(%s===undefined)", 0},
    {"varisnull", "V", &boolean, "(%s===null)", 0},
    {"vartype", "V", &integer, "$varType(%s)", PS_VARIANT},
    {"strtoint64", "s", &integer, "$parseInt(%s,0,true,64)", PS_PARSE_INT},
    {"strtoint64def", "si", &integer, "$parseInt(%s,%s,false,64)", PS_PARSE_INT},
    {"strtouint64", "s", &integer, "$parseInt(%s,0,true,0)", PS_PARSE_INT},
    {"strtouint64def", "si", &integer, "$parseInt(%s,%s,false,0)", PS_PARSE_INT},
    {"assigned", "p", &boolean, "(%s!=null)", 0},
    {"getarraylength", "A", &integer, "(%s).length", 0},
    {"uinttostr", "i", &string, "String(%s)", 0},
    {"int64tostr", "i", &string, "String(%s)", 0},
    {"uint64tostr", "i", &string, "String(%s)", 0},
    {"strget", "vi", &string, "$strGet((%s).v,%s)", PS_STR_INDEX},
    {"strget2", "si", &string, "$strGet(%s,%s)", PS_STR_INDEX},
    {"wstrget", "vi", &string, "$strGet((%s).v,%s)", PS_STR_INDEX},
    {"strset", "siv", &nothing, "$strSet(%s,%s,%s)", PS_STR_INDEX},
    {"wstrset", "siv", &nothing, "$strSet(%s,%s,%s)", PS_STR_INDEX},
    {"ansiuppercase", "s", &string, "(%s).toUpperCase()", 0},
    {"ansilowercase", "s", &string, "(%s).toLowerCase()", 0},
    {"int", "n", &real, "Math.trunc(%s)", 0},
    {"strtofloat", "s", &real, "$float(%s)", PS_FLOAT},
    {"padl", "si", &string, "$pad(%s,%s,' ',true)", PS_REPEAT},
    {"padr", "si", &string, "$pad(%s,%s,' ',false)", PS_REPEAT},
    {"padz", "si", &string, "$pad(%s,%s,'0',true)", PS_REPEAT},
    {"replicate", "si", &string, "$repeat((%s).charAt(0),%s)", PS_REPEAT},
    {"stringofchar", "si", &string, "$repeat((%s).charAt(0),%s)", PS_REPEAT},
    {"copy", "sii", &string, "$copy(%s,%s,%s)", PS_COPY},
    {"pos", "ss", &integer, "$pos(%s,%s)", PS_POS},
    {"delete", "vii", &nothing, "$delete(%s,%s,%s)", PS_DELETE},
    {"insert", "svi", &nothing, "$insert(%s,%s,%s)", PS_INSERT},
    {"trim", "s", &string, "(%s).trim()", 0},
    {"uppercase", "s", &string, "(%s).toUpperCase()", 0},
    {"lowercase", "s", &string, "(%s).toLowerCase()", 0},
    {"length", "a", &integer, "(%s).length", 0},
    {"low", "a", &integer, NULL, 0},
    {"high", "a", &integer, NULL, 0},
    {"inttostr", "i", &string, "String(%s)", 0},
    {"floattostr", "n", &string, "String(%s)", 0},
    {"strtoint", "s", &integer, "$parseInt(%s,0,true,32)", PS_PARSE_INT},
    {"strtointdef", "si", &integer, "$parseInt(%s,%s,false,32)", PS_PARSE_INT},
    {"chr", "i", &string, "$chr(%s)", PS_CHR},
    {"ord", "o", &integer, "(%s)", 0},
    {"integer", "o", &integer, "((%s)|0)", 0},
    {"byte", "o", &integer, "((%s)&255)", 0},
    {"word", "o", &integer, "((%s)&65535)", 0},
    {"boolean", "o", &boolean, "((%s)!==0)", 0},
    {"single", "n", &real, "Math.fround(%s)", 0},
    {"double", "n", &real, "(%s)", 0},
    {"real", "n", &real, "(%s)", 0},
    {"round", "n", &integer, "$round(%s)", PS_ROUND},
    {"trunc", "n", &integer, "Math.trunc(%s)", 0},
    {"abs", "n", NULL, "Math.abs(%s)", 0},
    {"sqr", "n", NULL, "$sqr(%s)", PS_SQR},
    {"sqrt", "n", &real, "Math.sqrt(%s)", 0},
    {"power", "nn", &real, "Math.pow(%s,%s)", 0},
    {"sin", "n", &real, "Math.sin(%s)", 0},
    {"cos", "n", &real, "Math.cos(%s)", 0},
    {"min", "nn", NULL, "Math.min(%s,%s)", 0},
    {"max", "nn", NULL, "Math.max(%s,%s)", 0},
};

static Value builtin_call(Parser *p, const PsBuiltin *fn) {
  Text args[4] = {0};
  size_t position = p->tok->start;
  Kind *result = fn->result, *first = NULL;
  need(p, "(");
  for (size_t i = 0; fn->signature[i]; i++) {
    if (i && !take(p, ",")) {
      fail(p, fmt(p, "missing argument to %s", fn->name));
    }
    if (at(p, ")")) {
      fail(p, fmt(p, "missing argument to %s", fn->name));
    }
    Value x = fn->signature[i] == 't'
                  ? expected_value(p, array_kind(p, &variant, 0, -1))
                  : expression(p, 1);
    if (!i) {
      first = x.type;
    }
    if (!fn->result && (!result || x.type == &real)) {
      result = x.type;
    }
    args[i] = x.code;
    switch (fn->signature[i]) {
    case 'i':
      check(p, &integer, x.type);
      break;
    case 's':
      check(p, &string, x.type);
      break;
    case 'v':
      check(p, &string, x.type);
      if (!x.box) {
        fail(p, "expected writable string variable");
      }
      args[i] = x.box;
      break;
    case 'n':
      if (!numeric(x.type)) {
        fail(p, fmt(p, "expected numeric argument to %s", fn->name));
      }
      break;
    case 'b':
      check(p, &boolean, x.type);
      break;
    case 'd':
      check(p, &dispatch_interface, x.type);
      break;
    case 't':
      check(p, array_kind(p, &variant, 0, -1), x.type);
      break;
    case 'w':
      if (x.type != &variant || !x.box) {
        fail(p, "expected writable variant");
      }
      break;
    case 'V':
      check(p, &variant, x.type);
      break;
    case 'p':
      if (x.type != &char_pointer && !interface_type(x.type) && !x.type->target &&
          !x.type->object && !eq(x.type->name, "callback") && x.type != &nil_type) {
        fail(p, "expected reference");
      }
      break;
    case 'A':
      if (!x.type->element) {
        fail(p, "expected array");
      }
      break;
    case 'a':
      if (x.type != &string && !x.type->element) {
        fail(p, "expected string or array");
      }
      break;
    case 'o':
      if (x.type == &string && eq(fn->name, "ord")) {
        /* Char and String share a frontend type. Check the scalar count at runtime. */
        p->builtin_flags |= PS_ORD_CHAR;
        args[i] = fmt(p, "$ordChar(%s)", x.code);
      } else if (x.type == &boolean) {
        args[i] = fmt(p, "((%s)?1:0)", x.code);
      } else {
        check(p, &integer, x.type);
      }
      break;
    }
  }
  if (at(p, ",")) {
    fail(p, fmt(p, "too many arguments to %s", fn->name));
  }
  need(p, ")");
  if (!fn->pattern) {
    int low = first == &string ? 1 : first->low;
    if (eq(fn->name, "low")) {
      return value(&integer, fmt(p, "%d", low));
    }
    if (first != &string && first->count >= 0) {
      return value(&integer, fmt(p, "%d", low + first->count - 1));
    }
    return value(&integer, fmt(p, "((%s).length+%d-1)", args[0], low));
  }
  if (eq(fn->name, "raiseexception")) {
    /* Preserve the originating procedure and source byte offset on rethrow. */
    return value(&nothing, fmt(p, fn->pattern, args[0], args[1],
                               p->routine ? p->routine->proc_index : 0, position));
  }
  p->builtin_flags |= fn->helper;
  return value(result, fmt(p, fn->pattern, args[0], args[1], args[2], args[3]));
}

static const PsBuiltin *builtin_find(Text n) {
  for (size_t i = 0; i < sizeof ps_builtins / sizeof *ps_builtins; i++) {
    if (eq(n, ps_builtins[i].name)) {
      return &ps_builtins[i];
    }
  }
  return NULL;
}

/* Scalar kinds share arithmetic lowering. Preserve the declared storage
 * width independently for SizeOf, including aliases of narrower types. */
static unsigned declared_bytes(Parser *p, Text n) {
  Binding *alias = find(p, n);
  if (alias && alias->alias) {
    return alias->storage_bytes;
  }

  static const struct {
    Text name;
    unsigned bytes;
  } widths[] = {{"byte", 1},     {"shortint", 1}, {"char", 1},     {"ansichar", 1},
                {"bytebool", 1}, {"boolean", 1},  {"word", 2},     {"smallint", 2},
                {"widechar", 2}, {"wordbool", 2}, {"tvartype", 2}, {"integer", 4},
                {"longint", 4},  {"cardinal", 4}, {"longword", 4}, {"single", 4},
                {"longbool", 4}, {"double", 8},   {"currency", 8}, {"int64", 8},
                {"uint64", 8},   {"real", 8}};

  for (size_t i = 0; i < sizeof widths / sizeof *widths; i++) {
    if (eq(n, widths[i].name)) {
      return widths[i].bytes;
    }
  }
  return 0;
}

static Value builtin(Parser *p, Text n) {
  if (eq(n, "sizeof")) {
    need(p, "(");
    Binding *b = find(p, p->tok->text);
    if (!b || b->alias || !b->storage_bytes) {
      fail(p, "SizeOf requires a variable of known scalar width");
    }
    p->tok++;
    need(p, ")");
    return value(&integer, fmt(p, "%u", b->storage_bytes));
  }
  const PsBuiltin *fn = builtin_find(n);
  if (!fn) {
    fail(p, fmt(p, "unknown function %s", n));
  }
  if (fn->result == &nothing) {
    fail(p, "procedure has no result");
  }
  return builtin_call(p, fn);
}

static int builtin_statement(Parser *p, Text n) {
  if (p->handlers && eq(n, "raiselastexception")) {
    if (take(p, "(")) {
      need(p, ")");
    }
    emit(p, "throw $error;");
    return 1;
  }
  const PsBuiltin *fn = builtin_find(n);
  if (!fn || fn->result != &nothing) {
    return 0;
  }
  Value v = builtin_call(p, fn);
  emit(p, fmt(p, "%s;", v.code));
  return 1;
}
