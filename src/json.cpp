#include "json.hpp"
#include <cstdio>
#include <cstdlib>

namespace {

struct parser {
    const std::string& s_;
    size_t i_ = 0;
    explicit parser(const std::string& src) : s_(src) {}

    void skip_ws() {
        while (i_ < s_.size()) {
            char c = s_[i_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++i_;
            else break;
        }
    }

    char expect(char c) {
        skip_ws();
        if (i_ >= s_.size() || s_[i_] != c) throw json_parse_error("unexpected character in JSON");
        return s_[i_++];
    }

    json_value parse_value() {
        skip_ws();
        if (i_ >= s_.size()) throw json_parse_error("unexpected end of JSON");
        char c = s_[i_];
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') {
            json_value v;
            v.kind_ = json_value::type::str;
            v.sval_ = parse_string();
            return v;
        }
        if (c == 't' || c == 'f') return parse_bool();
        if (c == 'n') return parse_null();
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number();
        throw json_parse_error("unexpected token in JSON");
    }

    std::string parse_string() {
        expect('"');
        std::string out;
        while (i_ < s_.size()) {
            char c = s_[i_++];
            if (c == '"') return out;
            if (c == '\\') {
                if (i_ >= s_.size()) break;
                char e = s_[i_++];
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
        throw json_parse_error("unterminated string in JSON");
    }

    json_value parse_object() {
        json_value v;
        v.kind_ = json_value::type::obj;
        expect('{');
        skip_ws();
        if (i_ < s_.size() && s_[i_] == '}') { ++i_; return v; }
        while (true) {
            skip_ws();
            if (i_ >= s_.size() || s_[i_] != '"') throw json_parse_error("expected string key");
            json_value k;
            k.kind_ = json_value::type::str;
            k.sval_ = parse_string();
            expect(':');
            json_value val = parse_value();
            v.obj_[k.sval_] = std::move(val);
            skip_ws();
            if (i_ >= s_.size()) break;
            char c = s_[i_++];
            if (c == ',') continue;
            if (c == '}') break;
            throw json_parse_error("malformed object in JSON");
        }
        return v;
    }

    json_value parse_array() {
        json_value v;
        v.kind_ = json_value::type::arr;
        expect('[');
        skip_ws();
        if (i_ < s_.size() && s_[i_] == ']') { ++i_; return v; }
        while (true) {
            json_value val = parse_value();
            v.arr_.push_back(std::move(val));
            skip_ws();
            if (i_ >= s_.size()) break;
            char c = s_[i_++];
            if (c == ',') continue;
            if (c == ']') break;
            throw json_parse_error("malformed array in JSON");
        }
        return v;
    }

    json_value parse_bool() {
        json_value v;
        v.kind_ = json_value::type::boolean;
        if (s_.compare(i_, 4, "true") == 0) { v.bval_ = true; i_ += 4; }
        else if (s_.compare(i_, 5, "false") == 0) { v.bval_ = false; i_ += 5; }
        else throw json_parse_error("invalid literal in JSON");
        return v;
    }

    json_value parse_null() {
        if (s_.compare(i_, 4, "null") != 0) throw json_parse_error("invalid literal in JSON");
        i_ += 4;
        return json_value();
    }

    json_value parse_number() {
        size_t start = i_;
        if (i_ < s_.size() && s_[i_] == '-') ++i_;
        while (i_ < s_.size()) {
            char c = s_[i_];
            if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E') ++i_;
            else break;
        }
        json_value v;
        v.kind_ = json_value::type::num;
        try { v.num_ = std::stod(s_.substr(start, i_ - start)); } catch (...) { throw json_parse_error("invalid number in JSON"); }
        return v;
    }
};

std::string escape_string(const std::string& in) {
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

void write_indent(std::string& out, int indent) {
    for (int d = 0; d < indent; ++d) out += "  ";
}

}

json_value json_value::parse(const std::string& text) {
    parser p(text);
    return p.parse_value();
}

std::string json_value::to_json(int indent) const {
    std::string out;
    switch (kind_) {
        case type::null: out = "null"; break;
        case type::boolean: out = bval_ ? "true" : "false"; break;
        case type::num: {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.7f", num_);
            out = buf;
            break;
        }
        case type::str: out = escape_string(sval_); break;
        case type::arr: {
            if (arr_.empty()) { out = "[]"; break; }
            out = "[\n";
            for (size_t k = 0; k < arr_.size(); ++k) {
                write_indent(out, indent + 1);
                out += arr_[k].to_json(indent + 1);
                if (k + 1 < arr_.size()) out += ",";
                out += "\n";
            }
            write_indent(out, indent);
            out += "]";
            break;
        }
        case type::obj: {
            if (obj_.empty()) { out = "{}"; break; }
            out = "{\n";
            size_t k = 0;
            for (auto& kv : obj_) {
                write_indent(out, indent + 1);
                out += escape_string(kv.first) + ": ";
                out += kv.second.to_json(indent + 1);
                if (++k < obj_.size()) out += ",";
                out += "\n";
            }
            write_indent(out, indent);
            out += "}";
            break;
        }
    }
    return out;
}
