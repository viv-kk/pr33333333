#include "document.h"
#include "json_parser.h"
#include "hash_t.h"
#include "vector_template.h"
#include <iostream>
#include <cmath>

Document::Document() {
    static int counter = 0;
    id = "doc_" + to_string(counter++);
}

Document::Document(const string& jsonStr) {
    cout << "[DOCUMENT][DEBUG] Constructor from JSON string, length: " << jsonStr.length() << endl;

    static int counter = 0;
    id = "doc_" + to_string(counter++);

    JsonParser parser;
    JsonValue jsonVal = parser.parse(jsonStr);

    if (jsonVal.getType() == JsonValue::OBJECT) {
        JsonObject* obj = jsonVal.getObject();
        if (obj) {
            cout << "[DOCUMENT][DEBUG] Parsed JSON object with " << obj->size() << " fields" << endl;

            // Конвертируем JsonObject в HashMap<string, string>
            for (size_t i = 0; i < obj->size(); i++) {
                const string& key = obj->getKey(i);
                const JsonValue& val = obj->getValue(i);

                string valueStr;
                switch (val.getType()) {
                    case JsonValue::STRING:
                        valueStr = val.getString();
                        break;
                    case JsonValue::NUMBER: {
                        double num = val.getNumber();
                        if (num == std::floor(num) && num == std::ceil(num)) {
                            valueStr = to_string(static_cast<long long>(num));
                        } else {
                            valueStr = to_string(num);
                        }
                        break;
                    }
                    case JsonValue::BOOL:
                        valueStr = val.getBool() ? "true" : "false";
                        break;
                    case JsonValue::NULL_VALUE:
                        valueStr = "null";
                        break;
                    default:
                        valueStr = JsonParser::serialize(val);
                        break;
                }
                data.put(key, valueStr);
                cout << "[DOCUMENT][DEBUG] Added field: " << key << " = " << valueStr << endl;
            }
        }
    }

    // Если в данных есть _id, используем его
    string existingId;
    if (data.get("_id", existingId) && !existingId.empty()) {
        id = existingId;
        cout << "[DOCUMENT][DEBUG] Using existing ID: " << id << endl;
    } else {
        cout << "[DOCUMENT][DEBUG] Using generated ID: " << id << endl;
    }
}

Document::Document(const HashMapT<string, string>& dataMap, const string& docId) {
    if (docId.empty()) {
        static int counter = 0;
        id = "doc_" + to_string(counter++);
    } else {
        id = docId;
    }
    data = dataMap;
}

string Document::getId() const {
    return id;
}

void Document::setData(const HashMapT<string, string>& newData) {
    data = newData;
}

HashMapT<string, string> Document::getData() const {
    return data;
}

string Document::to_json() const {
    string json = "{";
    auto items = data.items();
    bool first = true;

    // Add _id first
    json += "\"_id\":\"" + id + "\"";
    first = false;

    for (size_t i = 0; i < items.size(); i++) {//остальные поля
        if (items[i].first != "_id") {
            if (!first) {
                json += ",";
            }
            json += "\"" + items[i].first + "\":\"" + items[i].second + "\"";
            first = false;
        }
    }
    json += "}";
    return json;
}

bool Document::likeMatch(const string& value, const string& pattern) const {
    const char* valueStr = value.c_str();
    const char* patternStr = pattern.c_str();

    size_t vPos = 0, pPos = 0;
    size_t vLen = value.length(), pLen = pattern.length();

    while (pPos < pLen && vPos < vLen) {
        if (patternStr[pPos] == '%') {
            if (pPos == pLen - 1) return true;//в конце всегда тру

            size_t nextP = pPos + 1;
            while (nextP < pLen && patternStr[nextP] == '%') nextP++;//если повторяются
            if (nextP >= pLen) return true;
            //след символ после процента в стр значения
            while (vPos < vLen && valueStr[vPos] != patternStr[nextP]) {
                vPos++;
            }
            if (vPos >= vLen) return false;

            pPos = nextP;
        }
        else if (patternStr[pPos] == '_') {
            vPos++;
            pPos++;
        }
        else if (patternStr[pPos] == valueStr[vPos]) {//совпадение
            vPos++;
            pPos++;
        }
        else {
            return false;
        }
    }

    return (vPos == vLen && pPos == pLen) ||
           (pPos == pLen - 1 && patternStr[pPos] == '%');
}

bool Document::compareValues(const string& actual, const string& expected, ConditionType op) const {
    switch (op) {
        case ConditionType::EQUAL://равенство строк
            return actual == expected;

        case ConditionType::GREATER_THAN://больше
            try {
                double a = stod(actual);
                double b = stod(expected);
                return a > b;
            } catch (...) {
                return actual > expected;
            }

        case ConditionType::LESS_THAN://меньше
            try {
                double a = stod(actual);
                double b = stod(expected);
                return a < b;
            } catch (...) {
                return actual < expected;
            }

        case ConditionType::LIKE:
            return likeMatch(actual, expected);

        default:
            return false;
    }
}

bool Document::evaluateCondition(const QueryCondition& condition, const HashMapT<string, string>& docData) const {
    switch (condition.type) {
        case ConditionType::EQUAL:
        case ConditionType::GREATER_THAN:
        case ConditionType::LESS_THAN:
        case ConditionType::LIKE: {
            string actualValue;
            if (!docData.get(condition.field, actualValue)) {
                return false;
            }
            return compareValues(actualValue, condition.value, condition.type);
        }

        case ConditionType::IN: {
            string actualValue;
            if (!docData.get(condition.field, actualValue)) {
                return false;
            }
            for (size_t i = 0; i < condition.inValues.size(); i++) {
                if (actualValue == condition.inValues[i]) {
                    return true;//совпало
                }
            }
            return false;//не нашли
        }

        case ConditionType::AND: {
            for (size_t i = 0; i < condition.subConditions.size(); i++) {
                if (!evaluateCondition(condition.subConditions[i], docData)) {
                    return false;
                }
            }
            return true;
        }

        case ConditionType::OR: {
            for (size_t i = 0; i < condition.subConditions.size(); i++) {
                if (evaluateCondition(condition.subConditions[i], docData)) {
                    return true;
                }
            }
            return false;
        }

        default:
            return false;
    }
}

bool Document::matchesCondition(const QueryCondition& condition) const {
    return evaluateCondition(condition, data);
}