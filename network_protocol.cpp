#include "network_protocol.h"
#include "json_parser.h"
#include <sstream>
#include <iostream>
#include <iomanip>
#include <algorithm> 
using namespace std;

string escapeJsonString(const string& str) {
    ostringstream escaped;
    escaped << hex << setfill('0');
    
    for (size_t i = 0; i < str.length(); i++) {
        unsigned char c = str[i];
        
        // Обработка специальных символов
        switch (c) {
            case '"':  escaped << "\\\""; break;
            case '\\': escaped << "\\\\"; break;
            case '\b': escaped << "\\b"; break;
            case '\f': escaped << "\\f"; break;
            case '\n': escaped << "\\n"; break;
            case '\r': escaped << "\\r"; break;
            case '\t': escaped << "\\t"; break;
            default:
                if (c < 32 || c >= 127) {
                    // Не-ASCII символы
                    escaped << "\\u" << setw(4) << static_cast<int>(c);
                } else {
                    escaped << c;
                }
                break;
        }
    }
    return escaped.str();
}

string Request::toJson() const {
    ostringstream json;
    json << "{";
    json << "\"database\":\"" << database << "\",";
    json << "\"operation\":\"" << operation << "\",";
    json << "\"collection\":\"" << collection << "\"";
    
    if (!query.empty()) {
        json << ",\"query\":";
        if (query[0] == '{') {
            json << query;
        } else {
            json << "\"" << escapeJsonString(query) << "\"";
        }
    }
    
    json << ",\"data\":[";
    for (size_t i = 0; i < data.size(); ++i) {
        if (i > 0) json << ",";
        string item = data[i];
        if (item.size() >= 2 && item[0] == '{' && item[item.size()-1] == '}') {
            json << item;
        } else {
            json << "\"" << escapeJsonString(item) << "\"";
        }
    }
    json << "]";
    json << "}";
    
    return json.str();
}

Request Request::fromJson(const string& jsonStr) {    
    Request req;
    JsonParser parser;
    try {        
        JsonValue jsonVal = parser.parse(jsonStr);
        
        if (jsonVal.getType() != JsonValue::OBJECT) {
            throw runtime_error("JSON is not an object");
        }
        
        JsonObject* obj = jsonVal.getObject();
        if (!obj) {
            throw runtime_error("JsonObject is null");
        }
        
        // Получаем поля
        if (obj->contains("database")) {
            req.database = obj->get("database").getString();
        }
        
        if (obj->contains("operation")) {
            req.operation = obj->get("operation").getString();
        }
        
        if (obj->contains("collection")) {
            req.collection = obj->get("collection").getString();
        }
        
        if (obj->contains("query")) {
            JsonValue queryVal = obj->get("query");
            if (queryVal.getType() == JsonValue::STRING) {
                req.query = queryVal.getString();
            } else { 
                req.query = JsonParser::serialize(queryVal);
            }
        }
        
        if (obj->contains("data")) {
            JsonValue dataVal = obj->get("data");
            if (dataVal.getType() == JsonValue::ARRAY) {
                JsonArray* arr = dataVal.getArray();
                
                for (size_t i = 0; i < arr->size(); i++) {
                    JsonValue item = arr->get(i);
                    
                    if (item.getType() == JsonValue::STRING) {
                        req.data.push_back(item.getString());
                    } else {
                        req.data.push_back(JsonParser::serialize(item));
                    }
                }
            }
        }
        
    } catch (const exception& e) {
        cerr << "[REQUEST][ERROR] Failed to parse JSON: " << e.what() << endl;
        cerr << "[REQUEST][ERROR] JSON was: " << jsonStr << endl;
        throw;
    }
    
    return req;
}

string Response::toJson() const {
    ostringstream json;
    json << "{";
    json << "\"status\":\"" << status << "\",";
    json << "\"message\":\"" << escapeJsonString(message) << "\",";
    json << "\"count\":" << count << ",";
    json << "\"data\":[";
    for (size_t i = 0; i < data.size(); ++i) {
        if (i > 0) json << ",";
        
        if (!data[i].empty() && 
            ((data[i][0] == '{' && data[i][data[i].size()-1] == '}') ||
             (data[i][0] == '[' && data[i][data[i].size()-1] == ']'))) {
            
            JsonParser parser;
            try {
                JsonValue parsed = parser.parse(data[i]);
                json << data[i];
            } catch (...) {
                json << "\"" << escapeJsonString(data[i]) << "\"";
            }
        } else {
            json << "\"" << escapeJsonString(data[i]) << "\"";
        }
    }
    json << "]}";
    return json.str();
}

Response Response::fromJson(const string& json) {
    Response resp;
    JsonParser parser;
    try {
        JsonValue jsonVal = parser.parse(json);
        
        if (jsonVal.getType() != JsonValue::OBJECT) {
            throw runtime_error("Response is not a JSON object");
        }
        
        JsonObject* obj = jsonVal.getObject();
        
        if (obj->contains("status")) {
            resp.status = obj->get("status").getString();
        }
        
        if (obj->contains("message")) {
            resp.message = obj->get("message").getString();
        }
        
        if (obj->contains("count")) {
            JsonValue countVal = obj->get("count");
            if (countVal.getType() == JsonValue::NUMBER) {
                resp.count = static_cast<int>(countVal.getNumber());
            } else if (countVal.getType() == JsonValue::STRING) {
                try {
                    resp.count = stoi(countVal.getString());
                } catch (const exception& e) {
                    cerr << "[RESPONSE][ERROR] Invalid count value: " << e.what() << endl;
                    resp.count = 0;
                }
            }
        }
        
        if (obj->contains("data")) {
            JsonValue dataVal = obj->get("data");
            if (dataVal.getType() == JsonValue::ARRAY) {
                JsonArray* arr = dataVal.getArray();
                for (size_t i = 0; i < arr->size(); i++) {
                    JsonValue item = arr->get(i);
                    if (item.getType() == JsonValue::STRING) {
                        resp.data.push_back(item.getString());
                    } else {
                        resp.data.push_back(JsonParser::serialize(item));
                    }
                }
            }
        }
    } catch (const exception& e) {
        cerr << "[RESPONSE][ERROR] Failed to parse JSON response: " << e.what() << endl;
        resp.status = "error";
        resp.message = "Failed to parse response: " + string(e.what());
    }
    
    return resp;
}

bool isValidJsonString(const string& str) {
    if (str.empty()) return false;
    
    JsonParser parser;
    try {
        JsonValue parsed = parser.parse(str);
        return true;
    } catch (...) {
        return false;
    }
}