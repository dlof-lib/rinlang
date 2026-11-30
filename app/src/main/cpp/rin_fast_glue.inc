// ============================================================================
//  rin_fast_glue.inc — غراء RinFast (يُضمَّن في نهاية rin_interpreter.cpp)
// ============================================================================
//  المحرك السريع (rin_fast.cpp) وحدة ترجمة مستقلة؛ هذه المساعدات تحتاج دوالاً ساكنة/محلية الملف في
//  rin_interpreter.cpp (g_currentInterp ...) فتُعرَّف هنا، وتُطابق حرفياً ما يفعله المفسِّر الشجري
//  (Index/IndexSet/Neg/print) كي تكون المسارات البطيئة للمحرك السريع مطابقة تماماً للأصل بما فيها
//  رسائل الأخطاء وأكوادها.
// ============================================================================
namespace rin {

Interpreter::FastGuard::FastGuard(Interpreter* i) : prev(g_currentInterp) { g_currentInterp = i; }
Interpreter::FastGuard::~FastGuard() { g_currentInterp = static_cast<Interpreter*>(prev); }

// obj[idx] — نسخة حرفية من evaluate(IndexExpr)/Op::Index.
Value Interpreter::fastIndex(Value& obj, Value& idx, int line) {
    if (obj.type == Value::Type::ARRAY) {
        if (idx.type != Value::Type::NUMBER)
            throw errWithReason(diag::Code::E0021_InvalidIndex, line, "array index must be a number", "found a `" + idx.typeName() + "` index instead");
        long i = static_cast<long>(idx.number);
        if (i < 0 || static_cast<size_t>(i) >= obj.array->size()) {
            auto d = diagErr(diag::Code::E0021_InvalidIndex, line, "index out of range: " + std::to_string(i));
            d.diagnostic->withReason("this array has " + std::to_string(obj.array->size()) + " element(s) (valid indices: 0.." +
                                      (obj.array->empty() ? std::string("-") : std::to_string(obj.array->size() - 1)) + ")");
            throw d;
        }
        return (*obj.array)[static_cast<size_t>(i)];
    }
    if (obj.type == Value::Type::MAP) {
        if (const Value* hit = obj.map->findValue(idx)) return *hit;
        return Value::nil();
    }
    if (obj.type == Value::Type::STRING) {
        if (idx.type != Value::Type::NUMBER)
            throw errWithReason(diag::Code::E0021_InvalidIndex, line, "string index must be a number", "found a `" + idx.typeName() + "` index instead");
        long i = static_cast<long>(idx.number);
        if (i < 0 || static_cast<size_t>(i) >= obj.str.size()) {
            auto d = diagErr(diag::Code::E0021_InvalidIndex, line, "index out of range: " + std::to_string(i));
            d.diagnostic->withReason("this string has " + std::to_string(obj.str.size()) + " character(s)");
            throw d;
        }
        return Value::string(std::string(1, obj.str[static_cast<size_t>(i)]));
    }
    if (obj.type == Value::Type::INSTANCE && hasMagic(obj, "__getitem__")) {
        std::vector<Value> a{idx};
        return *callMagic(obj, "__getitem__", a, line);
    }
    if (obj.type == Value::Type::SET) {
        auto d = diagErr(diag::Code::E0004_InvalidType, line, "cannot index a `set`: it has no positions");
        d.diagnostic->withHint("use `s.has(x)` to test membership, or `s.toArray()[i]` to read by position");
        throw d;
    }
    throw diagErr(diag::Code::E0004_InvalidType, line, "cannot index a value of type `" + obj.typeName() + "`");
}

// obj[idx] = val — نسخة حرفية من Op::IndexSet (LiveGuard غير لازم: المحرك السريع لا يعمل مع liveActive_).
Value Interpreter::fastIndexSet(Value& obj, Value& idx, Value& val, int line) {
    if (obj.type == Value::Type::ARRAY) {
        if (idx.type != Value::Type::NUMBER)
            throw errWithReason(diag::Code::E0021_InvalidIndex, line, "array index must be a number", "found a `" + idx.typeName() + "` index instead");
        long i = static_cast<long>(idx.number);
        if (i == static_cast<long>(obj.array->size())) {
            obj.array->push_back(val);
        } else if (i < 0 || static_cast<size_t>(i) >= obj.array->size()) {
            auto d = diagErr(diag::Code::E0021_InvalidIndex, line, "index out of range: " + std::to_string(i));
            d.diagnostic->withReason("this array has " + std::to_string(obj.array->size()) + " element(s)")
             .withHint("use `arr[" + std::to_string(obj.array->size()) + "] = value` to append instead");
            throw d;
        } else {
            (*obj.array)[static_cast<size_t>(i)] = val;
        }
        return val;
    }
    if (obj.type == Value::Type::MAP) { obj.map->put(idx, val); return val; }
    if (obj.type == Value::Type::INSTANCE && hasMagic(obj, "__setitem__")) {
        std::vector<Value> a{idx, val};
        callMagic(obj, "__setitem__", a, line);
        return val;
    }
    throw diagErr(diag::Code::E0004_InvalidType, line, "cannot assign into a value of type `" + obj.typeName() + "` via `[]`");
}

// -x — نسخة حرفية من Op::Neg (مع __neg__ للأصناف).
Value Interpreter::fastNeg(Value& right, int line) {
    if (right.type == Value::Type::INSTANCE && right.instance) {
        std::string owner;
        auto method = findMethod(right.instance->className, "__neg__", &owner);
        if (method) {
            std::vector<Value> noArgs;
            Value bound = bindMethod(right, method, owner);
            return callFunction(bound.function, noArgs, line);
        }
    }
    if (right.type != Value::Type::NUMBER)
        throw diagErr(diag::Code::E0004_InvalidType, line, "unary `-` operand must be a number, found `" + right.typeName() + "`");
    return Value::num(-right.number);
}

// print a, b, ...;  (الشكل البسيط بلا سمات: sep=" " end="\n") — مطابق لـ exec(PrintStmt).
void Interpreter::fastPrint(std::vector<Value>& vals) {
    std::ostringstream body;
    for (size_t i = 0; i < vals.size(); i++) {
        if (i > 0) body << " ";
        body << vals[i].toDisplayString();
    }
    std::string content = body.str();
    output << lockRedact(content) << "\n";
}

} // namespace rin
