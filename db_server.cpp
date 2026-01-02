#include "db_server.h"
#include "QueryCondition.h"
#include <sys/socket.h>
#include "hash_t.h"
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <thread>
#include <memory>
#include <mutex>
#include <chrono>
#include <arpa/inet.h>
#include "json_parser.h"

using namespace std;

ConnectionManager::ConnectionManager() : running(false), serverSocket(-1) {
}

ConnectionManager::~ConnectionManager() {
    stop();
    auto dbItems = databases.items();
    for (size_t i = 0; i < dbItems.size(); i++) {
        delete dbItems[i].second;
    }
    
    auto mutexItems = dbMutexes.items();
    for (size_t i = 0; i < mutexItems.size(); i++) {
        delete mutexItems[i].second;//очистка мьютексов
    }
}

bool ConnectionManager::start(int port, int numWorkers) {
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0) {
        cerr << "[SERVER][ERROR] Failed to create socket, errno: " << errno << endl;
        return false;
    }
    
    int opt = 1;
    if (setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        cerr << "[SERVER][ERROR] Failed to set socket options, errno: " << errno << endl;
        close(serverSocket);
        return false;
    }
    
    sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port);
    
    if (bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {//сокет к адресу и порту
        cerr << "[SERVER][ERROR] Failed to bind socket to port " << port 
             << ", errno: " << errno << endl;
        close(serverSocket);
        return false;
    }
    
    if (listen(serverSocket, 10) < 0) {
        cerr << "[SERVER][ERROR] Failed to listen on socket, errno: " << errno << endl;
        close(serverSocket);
        return false;
    }

    struct timeval timeout;
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;
    if (setsockopt(serverSocket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        cerr << "[SERVER][WARN] Failed to set accept timeout, errno: " << errno << endl;
    } 
    
    running = true;
    for (int i = 0; i < numWorkers; ++i) {//запуск создение потоков
        workerThreads.push_back(thread(&ConnectionManager::workerThread, this));
    }
    
    cout << "[SERVER][SUCCESS] Started on port " << port 
         << " with " << numWorkers << " worker threads" << endl;

    thread([this, port]() {//прием покдключений
        struct timeval local_timeout;
        local_timeout.tv_sec = 1;
        local_timeout.tv_usec = 0;
        
        while (running) {
            sockaddr_in clientAddr;
            socklen_t clientLen = sizeof(clientAddr);

            int clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientLen);
            
            if (clientSocket < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    if (running) {//таймаут на асепт
                        continue;
                    } else {
                        break;
                    }
                } else if (errno == EINTR) {
                    continue;//пррвано сигналом таймаут
                } else {
                    cerr << "[SERVER][ERROR] Accept failed, errno: " << errno << endl;
                    if (!running) break;
                    continue;
                }
            }
            
            char clientIP[INET_ADDRSTRLEN];//апйи в строку
            inet_ntop(AF_INET, &clientAddr.sin_addr, clientIP, INET_ADDRSTRLEN);
            cout << "[SERVER] New client connected: socket=" << clientSocket 
                 << ", IP=" << clientIP << ":" << ntohs(clientAddr.sin_port) << endl;
            
            local_timeout.tv_sec = 30;//таймат чтения
            local_timeout.tv_usec = 0;
            if (setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, &local_timeout, sizeof(local_timeout)) < 0) {
                cerr << "[SERVER][WARN] Failed to set receive timeout for client " << clientSocket 
                     << ", errno: " << errno << endl;
            }
            
            thread([this, clientSocket, clientIP]() {//для каждого кл свой поток, + несколько запросов        
                char buffer[8192];
                while (running) {
                    memset(buffer, 0, sizeof(buffer));//очистка
                    int bytesRead = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
                    
                    if (bytesRead > 0) {
                        buffer[bytesRead] = '\0';
                        cout << "[SERVER] Received " << bytesRead << " bytes from client " << clientSocket << endl;
                        string requestStr(buffer);
                        if (!isValidJsonRequest(requestStr)) {
                            cerr << "[SERVER][ERROR] Invalid JSON request from client " << clientSocket << endl;
                            Response errorResp;
                            errorResp.status = "error";
                            errorResp.message = "Invalid JSON request";
                            string errorJson = errorResp.toJson();
                            send(clientSocket, errorJson.c_str(), errorJson.length(), 0);
                            continue;
                        }
                        
                        {//обработка запроса в рабочем поткое
                            lock_guard<mutex> lock(queueMutex);
                            requestQueue.push({clientSocket, string(buffer)});
                        }
                        queueCV.notify_one();
                        
                    } else if (bytesRead == 0) {
                        cout << "[SERVER] Client " << clientSocket << " disconnected" << endl;
                        break;
                    } else {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            continue;//таймаут чтения
                        } else {
                            cerr << "[SERVER][ERROR] Failed to receive data from client " << clientSocket 
                                 << ", errno: " << errno << endl;
                            break;
                        }
                    }
                }
                close(clientSocket);
                
            }).detach();
        }
    }).detach();
    
    return true;
}

bool ConnectionManager::isValidJsonRequest(const string& jsonStr) {
    if (jsonStr.empty()) {
        return false;
    }
    
    // Должен начинаться с '{'
    if (jsonStr[0] != '{') {
        cerr << "[SERVER][ERROR] JSON doesn't start with '{'" << endl;
        cerr << "[SERVER][ERROR] First 100 chars: " << jsonStr.substr(0, min(jsonStr.length(), 100ul)) << endl;
        return false;
    }
    
    int braceCount = 0;
    int bracketCount = 0;
    bool inString = false;
    bool escaped = false;
    
    for (size_t i = 0; i < jsonStr.length(); i++) {
        char c = jsonStr[i];
        
        if (escaped) {
            escaped = false;
            continue;
        }
        
        if (c == '\\') {
            escaped = true;
            continue;
        }
        
        if (c == '"') {
            inString = !inString;
            continue;
        }
        
        if (!inString) {
            if (c == '{') braceCount++;
            else if (c == '}') braceCount--;
            else if (c == '[') bracketCount++;
            else if (c == ']') bracketCount--;
        }
        
        if (braceCount < 0 || bracketCount < 0) {
            cerr << "[SERVER][ERROR] Unbalanced braces/brackets at position " << i << endl;
            cerr << "[SERVER][ERROR] Context: ..." 
                 << jsonStr.substr(max(0, (int)i-50), min(100ul, jsonStr.length()-max(0, (int)i-50))) 
                 << "..." << endl;
            return false;
        }
    }
    
    bool valid = (braceCount == 0 && bracketCount == 0 && !inString);
    if (!valid) {
        cerr << "[SERVER][ERROR] JSON validation failed: braces=" << braceCount 
             << ", brackets=" << bracketCount << ", inString=" << inString << endl;
        cerr << "[SERVER][ERROR] JSON length: " << jsonStr.length() << " bytes" << endl;
        
        // Выводим начало и конец для отладки
        if (jsonStr.length() > 200) {
            cerr << "[SERVER][ERROR] First 100 chars: " << jsonStr.substr(0, 100) << endl;
            cerr << "[SERVER][ERROR] Last 100 chars: " << jsonStr.substr(jsonStr.length() - 100) << endl;
        } else {
            cerr << "[SERVER][ERROR] Full JSON: " << jsonStr << endl;
        }
    }
    
    return valid;
}

void ConnectionManager::stop() {    
    if (!running) return;
    running = false;
    queueCV.notify_all();

    for (size_t i = 0; i < workerThreads.size(); ++i) {//завершение рабочих потоков
        if (workerThreads[i].joinable()) {
            workerThreads[i].join();
        }
    }
    
    if (serverSocket >= 0) {
        close(serverSocket);
        serverSocket = -1;
    }
    
    cout << "[SERVER] Stopped" << endl;
}

// В функции workerThread():
void ConnectionManager::workerThread() {        
    while (running) {
        pair<int, string> request;       
        {
            unique_lock<mutex> lock(queueMutex);
            queueCV.wait(lock, [this]() { 
                return !requestQueue.empty() || !running; 
            });
            
            if (!running && requestQueue.empty()) {
                break;
            }
            
            if (!requestQueue.empty()) {
                request = requestQueue.front();
                requestQueue.pop();
            } else {
                continue;
            }
        }
        processRequest(request.first, request.second);
    }
}

void ConnectionManager::processRequest(int clientSocket, const string& requestData) {
    cout << "[SERVER] Processing request from socket " << clientSocket 
         << ", data size: " << requestData.length() << endl;
    
    if (requestData.empty()) {
        cerr << "[SERVER][ERROR] Empty request from client " << clientSocket << endl;
        return;
    }
    
    try {
        Request req = Request::fromJson(requestData);
        cout << "[SERVER] Parsed request: db=" << req.database 
             << ", op=" << req.operation << ", coll=" << req.collection << endl;
        
        Response resp;
        
        if (req.operation == "insert") {
            cout << "[SERVER] Insert document into " << req.database 
                 << "." << req.collection << endl;
            resp = insertDocument(req);
        } else if (req.operation == "find") {
            cout << "[SERVER] Find documents in " << req.database 
                 << "." << req.collection << endl;
            resp = findDocuments(req);
        } else if (req.operation == "delete") {
            cout << "[SERVER] Delete documents from " << req.database 
                 << "." << req.collection << endl;
            resp = deleteDocuments(req);
        } else {
            cerr << "[SERVER][ERROR] Unknown operation: " << req.operation << endl;
            resp.status = "error";
            resp.message = "Unknown operation: " + req.operation;
        }
        
        string responseJson = resp.toJson();
        cout << "[SERVER] Sending response of size: " << responseJson.length() << " bytes" << endl;
        
        int bytesSent = send(clientSocket, responseJson.c_str(), responseJson.length(), 0);
        if (bytesSent < 0) {
            cerr << "[SERVER][ERROR] Failed to send response to client " << clientSocket 
                 << ", errno: " << errno << endl;
        } else {
            cout << "[SERVER] Sent " << bytesSent << " bytes to client " << clientSocket << endl;
        }
        
    } catch (const exception& e) {
        cerr << "[SERVER][ERROR] Exception processing request from client " << clientSocket 
             << ": " << e.what() << endl;
        cerr << "[SERVER][ERROR] Request data: " << requestData << endl;
        
        Response errorResp;
        errorResp.status = "error";
        errorResp.message = "Internal server error: " + string(e.what());
        
        string errorJson = errorResp.toJson();
        send(clientSocket, errorJson.c_str(), errorJson.length(), 0);
    }
}

Response ConnectionManager::insertDocument(const Request& req) {    
    cout << "[SERVER][DEBUG] Starting insertDocument for db=" << req.database 
         << ", coll=" << req.collection << endl;
    
    Response resp;
    resp.status = "error";  // По умолчанию ошибка
    resp.message = "Not initialized";
    resp.count = 0;
    
    // 1. Проверяем, есть ли уже мьютекс для этой БД
    cout << "[SERVER][DEBUG] Getting mutex for database: " << req.database << endl;
    
    mutex* mutexPtr = nullptr;
    {
        lock_guard<mutex> lock(mapMutex);
        bool mutexFound = dbMutexes.get(req.database, mutexPtr);
        cout << "[SERVER][DEBUG] mutexFound=" << mutexFound << ", mutexPtr=" << mutexPtr << endl;
        
        if (!mutexFound || !mutexPtr) {
            cout << "[SERVER][DEBUG] Creating new mutex for: " << req.database << endl;
            mutexPtr = new mutex();
            if (mutexPtr) {
                dbMutexes.put(req.database, mutexPtr);
                cout << "[SERVER][DEBUG] New mutex created: " << mutexPtr << endl;
            } else {
                cout << "[SERVER][ERROR] Failed to allocate mutex!" << endl;
                resp.message = "Failed to allocate database mutex";
                return resp;
            }
        }
    }
    
    if (!mutexPtr) {
        resp.status = "error";
        resp.message = "Failed to create database mutex";
        resp.count = 0;
        return resp;
    }
    
    cout << "[SERVER][DEBUG] Attempting to lock mutex: " << mutexPtr << endl;
    
    // 2. Безопасно захватываем мьютекс
    try {
        lock_guard<mutex> lock(*mutexPtr);
        cout << "[SERVER][DEBUG] Mutex locked successfully" << endl;
        
        // 3. Получаем или создаём базу данных
        Database* db = nullptr;
        {
            lock_guard<mutex> lock(mapMutex);
            Database* existingDb = nullptr;
            if (databases.get(req.database, existingDb)) {
                db = existingDb;
                cout << "[SERVER][DEBUG] Using existing database: " << req.database << endl;
            } else {
                cout << "[SERVER][DEBUG] Creating new database: " << req.database << endl;
                db = new Database(req.database);
                databases.put(req.database, db);
                cout << "[SERVER][DEBUG] New database created: " << db << endl;
            }
        }
        
        if (!db) {
            resp.status = "error";
            resp.message = "Failed to get or create database: " + req.database;
            resp.count = 0;
            return resp;
        }
        
        // 4. Получаем коллекцию
        cout << "[SERVER][DEBUG] Getting collection: " << req.collection << endl;
        Collection* coll = db->getCollection(req.collection);
        
        int insertedCount = 0;
        TVector<string> insertedIds;
        
        for (size_t i = 0; i < req.data.size(); i++) {
            try {
                cout << "[SERVER][DEBUG] Processing document " << i << endl;
                JsonParser parser;
                JsonValue jsonVal = parser.parse(req.data[i]);
                
                if (jsonVal.getType() != JsonValue::OBJECT) {
                    cerr << "[SERVER][WARN] Invalid JSON document (not an object): " << req.data[i] << endl;
                    continue;
                }
                
                JsonObject* obj = jsonVal.getObject();
                if (!obj || obj->size() == 0) {
                    cerr << "[SERVER][WARN] Empty JSON object: " << req.data[i] << endl;
                    continue;
                }
                
                string jsonStr = JsonParser::serialize(jsonVal);
                cout << "[SERVER][DEBUG] Calling coll.insert() for document" << endl;
                string result = coll->insert(jsonStr);
                cout << "[SERVER][DEBUG] Insert result: " << result << endl;
                
                if (result.find("successfully") != string::npos || result.find("ID:") != string::npos) {
                    insertedCount++;
                    
                    // Извлекаем ID
                    size_t idPos = result.find("ID: ");
                    if (idPos != string::npos) {
                        string id = result.substr(idPos + 4);
                        if (!id.empty() && id.back() == '.') {
                            id.pop_back();
                        }
                        insertedIds.push_back(id);
                    } else {
                        idPos = result.find("doc_");
                        if (idPos != string::npos) {
                            size_t endPos = result.find(' ', idPos);
                            if (endPos == string::npos) endPos = result.length();
                            string id = result.substr(idPos, endPos - idPos);
                            insertedIds.push_back(id);
                        }
                    }
                } else {
                    cerr << "[SERVER][WARN] Insert failed: " << result << endl;
                }
            } catch (const exception& e) {
                cerr << "[SERVER][ERROR] Failed to parse document: " << e.what() 
                     << "\nDocument: " << req.data[i] << endl;
                continue;
            }
        }
        
        resp.status = "success";
        if (insertedCount == 0) {
            resp.message = "No documents were inserted (all invalid or empty)";
        } else {
            resp.message = "Inserted " + to_string(insertedCount) + " document(s)";
        }
        resp.count = insertedCount;
        
        // Добавляем ID вставленных документов
        for (size_t i = 0; i < insertedIds.size(); i++) {
            resp.data.push_back("{\"id\":\"" + insertedIds[i] + "\"}");
        }
        
    } catch (const exception& e) {
        cerr << "[SERVER][ERROR] Exception in insertDocument: " << e.what() << endl;
        resp.status = "error";
        resp.message = "Internal server error: " + string(e.what());
        resp.count = 0;
    }
    
    return resp;
}

Response ConnectionManager::findDocuments(const Request& req) {    
    Response resp;
    Database* dbValue = nullptr;
    bool dbFound = databases.get(req.database, dbValue);
    
    if (!dbFound) {
        cerr << "[SERVER][ERROR] Database not found: " << req.database << endl;
        resp.status = "error";
        resp.message = "Database not found: " + req.database;
        resp.count = 0;
        return resp;
    }
    mutex* mutexPtr = nullptr;
    bool mutexFound = dbMutexes.get(req.database, mutexPtr);
    
    if (!mutexFound || !mutexPtr) {
        cerr << "[SERVER][ERROR] Database mutex not found: " << req.database << endl;
        resp.status = "error";
        resp.message = "Database not initialized: " + req.database;
        resp.count = 0;
        return resp;
    }
    lock_guard<mutex> lock(*mutexPtr);//ссфлка мьютекс для чтения
    
    Database* db = dbValue;
    Collection* coll = db->getCollection(req.collection);

    ConditionParser parser;
    QueryCondition condition = parser.parse(req.query);

    TVector<Document*> results = coll->find(condition);
    resp.status = "success";
    resp.message = "Found " + to_string(results.size()) + " document(s)";
    resp.count = results.size();
    
    for (size_t i = 0; i < results.size(); i++) {
        resp.data.push_back(results[i]->to_json());
    }
    
    return resp;
}

Response ConnectionManager::deleteDocuments(const Request& req) {    
    Response resp;
    mutex* mutexPtr = nullptr;
    bool mutexFound = dbMutexes.get(req.database, mutexPtr);
    
    if (!mutexFound || !mutexPtr) {
        cerr << "[SERVER][ERROR] Database not found: " << req.database << endl;
        resp.status = "error";
        resp.message = "Database not found: " + req.database;
        resp.count = 0;
        return resp;
    }
    
    bool lockAcquired = false;
    auto startTime = chrono::steady_clock::now();
    
    while (chrono::steady_clock::now() - startTime < chrono::seconds(3)) {
        if (mutexPtr->try_lock()) {
            lockAcquired = true;
            break;
        }
        this_thread::sleep_for(chrono::milliseconds(100));
    }
    
    if (lockAcquired) {
        Database* dbValue = nullptr;
        bool dbFound = databases.get(req.database, dbValue);
        
        if (!dbFound) {
            resp.status = "error";
            resp.message = "Database not found: " + req.database;
            resp.count = 0;
            mutexPtr->unlock();
            return resp;
        }
        
        Database* db = dbValue;
        Collection* coll = db->getCollection(req.collection);

        ConditionParser parser;
        QueryCondition condition = parser.parse(req.query);

        string result = coll->remove(condition);

        if (result.find("successfully") != string::npos) {
            resp.status = "success";
            resp.message = result;
            size_t spacePos = result.find(' ');
            if (spacePos != string::npos) {
                string countStr = result.substr(0, spacePos);
                try {
                    resp.count = stoi(countStr);
                } catch (const exception& e) {
                    cerr << "[SERVER][ERROR] Failed to parse delete count: " << e.what() 
                         << ", countStr: '" << countStr << "'" << endl;
                    resp.count = 0;
                    for (char c : result) {
                        if (isdigit(c)) {
                            resp.count = resp.count * 10 + (c - '0');
                        }
                    }
                }
            } else {
                resp.count = 1;
            }
        } else if (result.find("No documents found") != string::npos) {
            resp.status = "success";
            resp.message = result;
            resp.count = 0;
        } else {
            resp.status = "error";
            resp.message = result;
            resp.count = 0;
        }

        mutexPtr->unlock();
        
    } else {
        cerr << "[SERVER][ERROR] Database lock timeout for delete: " << req.database << endl;
        resp.status = "error";
        resp.message = "Database lock timeout for: " + req.database;
        resp.count = 0;
    }
    return resp;
}

// В db_server.cpp добавьте
bool isCompleteJson(const string& str) {
    if (str.empty() || str[0] != '{') return false;
    
    int braceCount = 0;
    bool inString = false;
    bool escaped = false;
    
    for (size_t i = 0; i < str.length(); i++) {
        char c = str[i];
        
        if (escaped) {
            escaped = false;
            continue;
        }
        
        if (c == '\\') {
            escaped = true;
            continue;
        }
        
        if (c == '"') {
            inString = !inString;
            continue;
        }
        
        if (!inString) {
            if (c == '{') braceCount++;
            else if (c == '}') braceCount--;
        }
    }
    
    return braceCount == 0 && !inString;
}