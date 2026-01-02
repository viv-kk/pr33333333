#include "collection.h"
#include "json_parser.h"
#include <fstream>
#include <cstdio>
#include <string>
#include <cmath>
#include <iostream>
#include <atomic>

Collection::Collection(const string& collectionName) : name(collectionName) {
    cout << "[COLLECTION][DEBUG] Creating collection: " << collectionName << endl;
    loadFromDisk();
    cout << "[COLLECTION][DEBUG] Collection created, size=" << documents.size() << endl;
}

bool Collection::loadFromDisk() {
    string filename = getFilename();
    cout << "[COLLECTION][DEBUG] loadFromDisk: " << filename << endl;

    std::ifstream file(filename.c_str());
    if (!file.is_open()) {
        cout << "[COLLECTION][DEBUG] File does not exist, creating empty collection" << endl;
        return true;
    }

    cout << "[COLLECTION][DEBUG] File opened successfully" << endl;

    string jsonContent;
    char buffer[4096];
    size_t totalRead = 0;

    cout << "[COLLECTION][DEBUG] Starting to read file..." << endl;
    try {
        while (file.read(buffer, sizeof(buffer))) {
            size_t bytesRead = file.gcount();
            jsonContent += string(buffer, bytesRead);
            totalRead += bytesRead;
            cout << "[COLLECTION][DEBUG] Read " << bytesRead << " bytes, total: " << totalRead << endl;
        }

        if (file.gcount() > 0) {
            size_t bytesRead = file.gcount();
            jsonContent += string(buffer, bytesRead);
            totalRead += bytesRead;
            cout << "[COLLECTION][DEBUG] Final read: " << bytesRead << " bytes, total: " << totalRead << endl;
        }
    } catch (const exception& e) {
        cout << "[COLLECTION][ERROR] Exception while reading: " << e.what() << endl;
        file.close();
        return false;
    }

    file.close();
    cout << "[COLLECTION][DEBUG] File closed, total size: " << totalRead << " bytes" << endl;

    if (jsonContent.empty()) {
        cout << "[COLLECTION][DEBUG] File is empty" << endl;
        return true;
    }

    cout << "[COLLECTION][DEBUG] First 200 chars of content: "
         << jsonContent.substr(0, min(200ul, jsonContent.length())) << endl;

    // Используем публичный метод parse
    JsonParser parser;
    JsonValue jsonValue = parser.parse(jsonContent);

    cout << "[COLLECTION][DEBUG] JSON parsed successfully" << endl;
    cout << "[COLLECTION][DEBUG] jsonValue type: " << (int)jsonValue.getType() << endl;

    if (jsonValue.getType() != JsonValue::ARRAY) {
        cerr << "[COLLECTION] Error: File " << filename << " does not contain a JSON array" << endl;
        cerr << "[COLLECTION] Actual type: " << (int)jsonValue.getType() << endl;
        return false;
    }

    cout << "[COLLECTION][DEBUG] Type is ARRAY, getting array pointer..." << endl;

    JsonArray* documentsArray = jsonValue.getArray();
    if (!documentsArray) {
        cerr << "[COLLECTION] Error: documentsArray is null!" << endl;
        return false;
    }

    cout << "[COLLECTION][DEBUG] Array size: " << documentsArray->size() << endl;

    documents.clear();
    cout << "[COLLECTION][DEBUG] documents cleared" << endl;

    for (size_t i = 0; i < documentsArray->size(); i++) {
        cout << "[COLLECTION][DEBUG] Processing document " << i << " of " << documentsArray->size() << endl;

        JsonValue& docValue = documentsArray->get(i);
        cout << "[COLLECTION][DEBUG] docValue type: " << (int)docValue.getType() << endl;

        if (docValue.getType() != JsonValue::OBJECT) {
            cerr << "[COLLECTION] Warning: Document " << i << " is not a JSON object" << endl;
            continue;
        }

        JsonObject* obj = docValue.getObject();
        if (!obj) {
            cerr << "[COLLECTION] Warning: obj is null for document " << i << endl;
            continue;
        }

        cout << "[COLLECTION][DEBUG] Object size: " << obj->size() << endl;

        // Конвертируем JsonObject в HashMap<string, string>
        HashMapT<string, string> docData;
        string docId;

        for (size_t j = 0; j < obj->size(); j++) {
            cout << "[COLLECTION][DEBUG] Processing field " << j << " of " << obj->size() << endl;

            const string& key = obj->getKey(j);
            cout << "[COLLECTION][DEBUG] Key: " << key << endl;

            const JsonValue& val = obj->getValue(j);
            cout << "[COLLECTION][DEBUG] Value type: " << (int)val.getType() << endl;

            string valueStr;
            switch (val.getType()) {
                case JsonValue::STRING:
                    valueStr = val.getString();
                    cout << "[COLLECTION][DEBUG] String value: " << valueStr << endl;
                    break;
                case JsonValue::NUMBER: {
                    double num = val.getNumber();
                    cout << "[COLLECTION][DEBUG] Number value: " << num << endl;
                    if (num == floor(num) && num == ceil(num)) {
                        valueStr = to_string(static_cast<long long>(num));
                    } else {
                        valueStr = to_string(num);
                    }
                    break;
                }
                case JsonValue::BOOL:
                    valueStr = val.getBool() ? "true" : "false";
                    cout << "[COLLECTION][DEBUG] Bool value: " << valueStr << endl;
                    break;
                case JsonValue::NULL_VALUE:
                    valueStr = "null";
                    cout << "[COLLECTION][DEBUG] Null value" << endl;
                    break;
                default:
                    // Для вложенных объектов и массивов сериализуем
                    valueStr = JsonParser::serialize(val);
                    cout << "[COLLECTION][DEBUG] Complex value, serialized: " << valueStr.substr(0, 50) << endl;
                    break;
            }

            cout << "[COLLECTION][DEBUG] Calling docData.put()" << endl;
            docData.put(key, valueStr);
            cout << "[COLLECTION][DEBUG] docData.put() completed" << endl;

            if (key == "_id") {
                docId = valueStr;
            }
        }

        // Если нет _id, генерируем его
        if (docId.empty()) {
            static int counter = 0;
            docId = "doc_" + to_string(counter++);
            docData.put("_id", docId);
        }

        cout << "[COLLECTION][DEBUG] Creating Document object" << endl;
        Document* doc = new Document(docData, docId);

        cout << "[COLLECTION][DEBUG] Calling documents.put()" << endl;
        documents.put(docId, doc);  // ИСПРАВЛЕНО: используем уже созданный объект
        cout << "[COLLECTION][DEBUG] documents.put() completed for document " << i << endl;
    }

    return true;
}

bool Collection::saveToDisk() {
    string filename = getFilename();
    std::ofstream file(filename.c_str());
    if (!file.is_open()) {
        return false;
    }

    file << "[" << std::endl;
    auto items = documents.items();
    bool first = true;

    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].second != nullptr) {  // Check for null pointer
            if (!first) {
                file << "," << std::endl;
            }
            string jsonStr = items[i].second->to_json();
            file << " " << jsonStr;
            first = false;
        }
    }
    file << std::endl << "]" << std::endl;  // Добавить перевод строки перед закрывающей скобкой
    file.close();
    return true;
}

string Collection::getFilename() const {
    return name + ".json";
}

string Collection::insert(const string& jsonData) {
    JsonParser parser;
    JsonValue jsonVal = parser.parse(jsonData);

    if (jsonVal.getType() != JsonValue::OBJECT) {
        return "Error: Invalid JSON object";
    }

    JsonObject* obj = jsonVal.getObject();
    if (!obj || obj->size() == 0) {
        return "Error: Empty JSON object";
    }

    // Конвертируем JsonObject в HashMap<string, string> для Document
    HashMapT<string, string> newDocData;
    string existingId;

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
                // Используем std::floor и std::ceil
                if (num == std::floor(num) && num == std::ceil(num)) {
                    // Целое число
                    valueStr = to_string(static_cast<long long>(num));
                } else {
                    // Дробное число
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
                // Для вложенных объектов и массивов сериализуем
                valueStr = JsonParser::serialize(val);
                break;
        }
        newDocData.put(key, valueStr);

        if (key == "_id") {
            existingId = valueStr;
        }
    }

    // Генерация ID, если его нет
    string docId;
    if (!existingId.empty()) {
        docId = existingId;
        // Проверяем, существует ли уже документ с таким ID
        if (documents.contains(docId)) {  // Используем contains
            return "Error: Document with ID '" + docId + "' already exists";
        }
    } else {
        static std::atomic<int> counter{0};
        docId = "doc_" + to_string(static_cast<int>(std::time(nullptr))) +
               "_" + to_string(std::rand() % 10000) + "_" + to_string(counter.fetch_add(1));
        newDocData.put("_id", docId);
    }

    Document* newDoc = new Document(newDocData, docId);
    documents.put(docId, newDoc);

    if (saveToDisk()) {
        return "Document inserted successfully. ID: " + docId;
    } else {
        // Remove and delete the document to prevent memory leak
        Document* docToRemove = nullptr;
        if (documents.get(docId, docToRemove)) {
            documents.remove(docId);
            delete docToRemove;  // Free the memory
        }
        return "Error: Failed to save document to disk.";
    }
}

TVector<Document*> Collection::find(const QueryCondition& condition) {  // Возвращаем указатели
    TVector<Document*> results;  // Теперь вектор указателей
    auto items = documents.items();

    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].second->matchesCondition(condition)) {  // Используем ->
            results.push_back(items[i].second);  // Добавляем указатель
        }
    }
    return results;
}

string Collection::remove(const QueryCondition& condition) {
    TVector<Document*> toRemove = find(condition);// находим что удалить
    size_t count = toRemove.size();

    for (size_t i = 0; i < toRemove.size(); i++) {
        documents.remove(toRemove[i]->getId());
    }

    if (count > 0) {
        if (saveToDisk()) {
            return to_string(count) + string(" document(s) deleted successfully.");
        } else {
            return string("Error: Failed to save changes to disk.");
        }
    } else {
        return "No documents found matching the condition.";
    }
}

size_t Collection::size() const {
    return documents.size();
}

Collection::~Collection() {
    auto items = documents.items();
    for (size_t i = 0; i < items.size(); i++) {
        delete items[i].second;  // Освобождаем память
    }
}