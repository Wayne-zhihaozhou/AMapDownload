#pragma once
#include <string>
#include <vector>
#include <map>
#include <stdexcept>

class JsonValue {
public:
    enum class Type { Null, Bool, Num, Str, Arr, Obj };

    Type type = Type::Null;
    bool bval = false;
    double num = 0;
    std::string sval;
    std::vector<JsonValue> arr;
    std::map<std::string, JsonValue> obj;

    bool isObj() const { return type == Type::Obj; }
    bool isArr() const { return type == Type::Arr; }
    bool isStr() const { return type == Type::Str; }
    bool isNum() const { return type == Type::Num; }

    const JsonValue* member(const std::string& key) const {
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    const JsonValue& at(const std::string& key) const {
        static const JsonValue nullVal;
        auto it = obj.find(key);
        if (it == obj.end()) return nullVal;
        return it->second;
    }
    bool asBool(bool def = false) const { return type == Type::Bool ? bval : def; }
    double asNum(double def = 0) const { return type == Type::Num ? num : def; }
    std::string asStr() const { return type == Type::Str ? sval : std::string(); }

    static JsonValue parse(const std::string& text);
    std::string toJson(int indent = 0) const;
};

class JsonParseError : public std::runtime_error {
public:
    explicit JsonParseError(const std::string& m) : std::runtime_error(m) {}
};
