#pragma once
#include <string>
#include <vector>
#include <map>
#include <stdexcept>

class json_value {
public:
    enum class type { null, boolean, num, str, arr, obj };

    type type = type::null;
    bool bval = false;
    double num = 0;
    std::string sval;
    std::vector<json_value> arr;
    std::map<std::string, json_value> obj;

    bool is_obj() const { return type == type::obj; }
    bool is_arr() const { return type == type::arr; }
    bool is_str() const { return type == type::str; }
    bool is_num() const { return type == type::num; }

    const json_value* member(const std::string& key) const {
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    }
    const json_value& at(const std::string& key) const {
        static const json_value null_val;
        auto it = obj.find(key);
        if (it == obj.end()) return null_val;
        return it->second;
    }
    bool as_bool(bool def = false) const { return type == type::boolean ? bval : def; }
    double as_num(double def = 0) const { return type == type::num ? num : def; }
    std::string as_str() const { return type == type::str ? sval : std::string(); }

    static json_value parse(const std::string& text);
    std::string to_json(int indent = 0) const;
};

class json_parse_error : public std::runtime_error {
public:
    explicit json_parse_error(const std::string& m) : std::runtime_error(m) {}
};
