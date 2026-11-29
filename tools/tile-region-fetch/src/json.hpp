#pragma once
#include <string>
#include <vector>
#include <map>
#include <stdexcept>

class json_value {
public:
    enum class type { null, boolean, num, str, arr, obj };

    type kind_ = type::null;
    bool bval_ = false;
    double num_ = 0;
    std::string sval_;
    std::vector<json_value> arr_;
    std::map<std::string, json_value> obj_;

    bool is_obj() const { return kind_ == type::obj; }
    bool is_arr() const { return kind_ == type::arr; }
    bool is_str() const { return kind_ == type::str; }
    bool is_num() const { return kind_ == type::num; }

    const json_value* member(const std::string& key) const {
        auto it = obj_.find(key);
        return it == obj_.end() ? nullptr : &it->second;
    }
    const json_value& at(const std::string& key) const {
        static const json_value null_val;
        auto it = obj_.find(key);
        if (it == obj_.end()) return null_val;
        return it->second;
    }
    bool as_bool(bool def = false) const { return kind_ == type::boolean ? bval_ : def; }
    double as_num(double def = 0) const { return kind_ == type::num ? num_ : def; }
    std::string as_str() const { return kind_ == type::str ? sval_ : std::string(); }

    static json_value parse(const std::string& text);
    std::string to_json(int indent = 0) const;
};

class json_parse_error : public std::runtime_error {
public:
    explicit json_parse_error(const std::string& m) : std::runtime_error(m) {}
};
