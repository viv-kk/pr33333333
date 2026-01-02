#ifndef DOCUMENT_H
#define DOCUMENT_H

#include "hash_t.h"
#include "QueryCondition.h"
#include <string>
#include <ctime>
#include <cstdlib>
using namespace std;

class Document {
private:
    HashMapT<string, string> data;
    string id;

    bool evaluateCondition(const QueryCondition& condition, const HashMapT<string, string>& docData) const;
    bool compareValues(const string& actual, const string& expected, ConditionType op) const;
    bool likeMatch(const string& value, const string& pattern) const;

public:
    Document();
    Document(const string& jsonStr);
    Document(const HashMapT<string, string>& dataMap, const string& docId = "");
    Document(const Document& other) = default;
    Document& operator=(const Document& other) = default;
    Document(Document&& other) noexcept = default;
    Document& operator=(Document&& other) noexcept = default;
    string getId() const;
    void setData(const HashMapT<string, string>& newData);
    HashMapT<string, string> getData() const;
    string to_json() const;
    bool matchesCondition(const QueryCondition& condition) const;
};

#endif
