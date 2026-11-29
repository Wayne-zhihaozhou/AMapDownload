#include "json.hpp"
#include <cstdio>
#include <cstdlib>

namespace {

struct Parser {
    const std::string& s;
    size_t i = 0;
    explicit Parser(const std::string& src) : s(src) {}

    void skipWs() {
        while (i < s.size()) {
            char c = s[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++i;
            else break;
        }
    }

    char expect(char c) {
        skipWs();
        if (i >= s.size() || s[i] != c) throw JsonParseError("unexpected character in JSON");
        return s[i++];
    }

    JsonValue parseValue() {
        skipWs();
        if (i >= s.size()) throw JsonParseError("unexpected end of JSON");
        char c = s[i];
        if (c == '{') return parseObject();
        if (c == '[') return parseArray();
        if (c == '"') {
            JsonValue v;
            v.type = JsonValue::Type::Str;
            v.sval = parseString();
            return v;
        }
        if (c == 't' || c == 'f') return parseBool();
        if (c == 'n') return parseNull();
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        throw JsonParseError("unexpected token in JSON");
    }

    std::string parseString() {
        expect('"');
        std::string out;
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return out;
            if (c == '\\') {
                if (i >= s.size()) break;
                char e = s[i++];
                switch (e) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case '/': out += '/'; break;
                    case '\\': out += '\\'; break;
                    case '"': out += '"'; break;
                    default: out += e; break;
                }
            } else {
                out += c;
            }
        }
        throw JsonParseError("unterminated string in JSON");
    }

    JsonValue parseObject() {
        JsonValue v;
        v.type = JsonValue::Type::Obj;
        expect('{');
        skipWs();
        if (i < s.size() && s[i] == '}') { ++i; return v; }
        while (true) {
            skipWs();
            if (i >= s.size() || s[i] != '"') throw JsonParseError("expected string key");
            JsonValue k;
            k.type = JsonValue::Type::Str;
            k.sval = parseString();
            expect(':');
            JsonValue val = parseValue();
            v.obj[k.sval] = std::move(val);
            skipWs();
            if (i >= s.size()) break;
            char c = s[i++];
            if (c == ',') continue;
            if (c == '}') break;
            throw JsonParseError("malformed object in JSON");
        }
        return v;
    }

    JsonValue parseArray() {
        JsonValue v;
        v.type = JsonValue::Type::Arr;
        expect('[');
        skipWs();
        if (i < s.size() && s[i] == ']') { ++i; return v; }
        while (true) {
            JsonValue val = parseValue();
            v.arr.push_back(std::move(val));
            skipWs();
            if (i >= s.size()) break;
            char c = s[i++];
            if (c == ',') continue;
            if (c == ']') break;
            throw JsonParseError("malformed array in JSON");
        }
        return v;
    }

    JsonValue parseBool() {
        JsonValue v;
        v.type = JsonValue::Type::Bool;
        if (s.compare(i, 4, "true") == 0) { v.bval = true; i += 4; }
        else if (s.compare(i, 5, "false") == 0) { v.bval = false; i += 5; }
        else throw JsonParseError("invalid literal in JSON");
        return v;
    }

    JsonValue parseNull() {
        if (s.compare(i, 4, "null") != 0) throw JsonParseError("invalid literal in JSON");
        i += 4;
        return JsonValue();
    }

    JsonValue parseNumber() {
        size_t start = i;
        if (i < s.size() && s[i] == '-') ++i;
        while (i < s.size()) {
            char c = s[i];
            if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E') ++i;
            else break;
        }
        JsonValue v;
        v.type = JsonValue::Type::Num;
        try { v.num = std::stod(s.substr(start, i - start)); } catch (...) { throw JsonParseError("invalid number in JSON"); }
        return v;
    }
};

std::string escapeString(const std::string& in) {
    std::string out = "\"";
    for (char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            default: out += c; break;
        }
    }
    out += "\"";
    return out;
}

void writeIndent(std::string& out, int indent) {
    for (int d = 0; d < indent; ++d) out += "  ";
}

}

JsonValue JsonValue::parse(const std::string& text) {
    Parser p(text);
    return p.parseValue();
}

std::string JsonValue::toJson(int indent) const {
    std::string out;
    switch (type) {
        case Type::Null: out = "null"; break;
        case Type::Bool: out = bval ? "true" : "false"; break;
        case Type::Num: {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.7f", num);
            out = buf;
            break;
        }
        case Type::Str: out = escapeString(sval); break;
        case Type::Arr: {
            if (arr.empty()) { out = "[]"; break; }
            out = "[\n";
            for (size_t k = 0; k < arr.size(); ++k) {
                writeIndent(out, indent + 1);
                out += arr[k].toJson(indent + 1);
                if (k + 1 < arr.size()) out += ",";
                out += "\n";
            }
            writeIndent(out, indent);
            out += "]";
            break;
        }
        case Type::Obj: {
            if (obj.empty()) { out = "{}"; break; }
            out = "{\n";
            size_t k = 0;
            for (auto& kv : obj) {
                writeIndent(out, indent + 1);
                out += escapeString(kv.first) + ": ";
                out += kv.second.toJson(indent + 1);
                if (++k < obj.size()) out += ",";
                out += "\n";
            }
            writeIndent(out, indent);
            out += "}";
            break;
        }
    }
    return out;
}
