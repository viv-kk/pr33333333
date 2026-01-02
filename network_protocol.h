#ifndef NETWORK_PROTOCOL_H
#define NETWORK_PROTOCOL_H

#include "vector_template.h"
#include <string>

using namespace std;

struct Request {
    string database;
    string operation;
    string collection;
    string query;
    TVector<string> data;
    
    string toJson() const;
    static Request fromJson(const string& json);
};

struct Response {
    string status;
    string message;
    int count;
    TVector<string> data;
    
    string toJson() const;
    static Response fromJson(const string& json);
};

#endif // NETWORK_PROTOCOL_H