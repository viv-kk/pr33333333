#include "database.h"
#include <sys/stat.h>
#include <iostream>
#include <sys/types.h>
#include <mutex>

Database::Database(const string& dbName) : name(dbName) {
    cout << "[DATABASE][DEBUG] Creating database: " << dbName << endl;
    ensureDirectory();
    cout << "[DATABASE][DEBUG] Database created: " << dbName << endl;
}

Database::~Database() {
    cout << "[DATABASE][DEBUG] Destroying database: " << name << endl;
    // Синхронизируем доступ к коллекциям при уничтожении
    std::lock_guard<std::mutex> lock(collectionMutex);
    auto items = collections.items();
    for (size_t i = 0; i < items.size(); i++) {
        delete items[i].second;
    }
    cout << "[DATABASE][DEBUG] Database destroyed: " << name << endl;
}

void Database::ensureDirectory() {
    struct stat st;
    if (stat(name.c_str(), &st) != 0) {
#ifdef _WIN32
        _mkdir(name.c_str());
#else
        mkdir(name.c_str(), 0755);
#endif
    }
}

Collection* Database::getCollection(const string& collectionName) {
    // Синхронизируем доступ к коллекциям
    std::lock_guard<std::mutex> lock(collectionMutex);

    Collection* coll = nullptr;
    if (collections.get(collectionName, coll)) {
        return coll;
    } else {
        string fullPath = name + "/" + collectionName;
        coll = new Collection(fullPath);
        collections.put(collectionName, coll);
        return coll;
    }
}