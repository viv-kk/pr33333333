#ifndef DB_SERVER_H
#define DB_SERVER_H

#include "database.h"
#include "hash_t.h"
#include "vector_template.h"
#include <mutex>
#include <condition_variable>
#include <queue>
#include <thread>
#include <memory>
#include "network_protocol.h"

class ConnectionManager {
private:
    bool running;
    int serverSocket;
    
    HashMapT<string, Database*> databases;
    HashMapT<string, mutex*> dbMutexes; 
    mutex mapMutex;
    
    queue<pair<int, string>> requestQueue;
    mutex queueMutex;
    condition_variable queueCV;
    
    TVector<thread> workerThreads; 
    
    bool isValidJsonRequest(const string& jsonStr);
    
    void workerThread();
    void processRequest(int clientSocket, const string& requestData);
    
    Response insertDocument(const Request& req);
    Response findDocuments(const Request& req);
    Response deleteDocuments(const Request& req);
    
public:
    ConnectionManager();
    ~ConnectionManager();
    
    bool start(int port, int numWorkers = 4);
    void stop();
};

#endif // DB_SERVER_H