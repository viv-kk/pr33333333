#ifndef HASH_TT_H
#define HASH_TT_H

#include "HashMap.h"

// Реализация шаблонных методов HashMapT

template<typename K, typename V>
HashNode<K, V>::HashNode(const K& k, const V& v) 
    : key(k), value(v), next(nullptr) {}

template<typename K, typename V>
size_t HashMapT<K, V>::hash(const K& key) const {
    size_t hash = 5381;
    for (size_t i = 0; i < key.length(); ++i) {
        hash = ((hash << 5) + hash) + key[i];
    }
    return hash % capacity;
}

template<typename K, typename V>
void HashMapT<K, V>::rehash() {
    size_t oldCapacity = capacity;
    capacity *= 2;
    
    HashNode<K, V>** newTable = new HashNode<K, V>*[capacity];
    for (size_t i = 0; i < capacity; ++i) {
        newTable[i] = nullptr;
    }

    for (size_t i = 0; i < oldCapacity; ++i) {
        HashNode<K, V>* node = table[i];
        while (node != nullptr) {
            HashNode<K, V>* next = node->next;
            size_t index = hash(node->key);
            node->next = newTable[index];
            newTable[index] = node;
            node = next;
        }
    }
    
    delete[] table;
    table = newTable;
}

template<typename K, typename V>
HashMapT<K, V>::HashMapT(size_t initialCapacity, double lf) 
    : capacity(initialCapacity), sizeCount(0), loadFactor(lf) {
    table = new HashNode<K, V>*[capacity];
    for (size_t i = 0; i < capacity; ++i) {
        table[i] = nullptr;
    }
}

template<typename K, typename V>
HashMapT<K, V>::~HashMapT() {
    clear();
    delete[] table;
}

template<typename K, typename V>
void HashMapT<K, V>::put(const K& key, const V& value) {
    if (static_cast<double>(sizeCount) / capacity >= loadFactor) {
        rehash();
    }

    size_t index = hash(key);
    HashNode<K, V>* node = table[index];
    HashNode<K, V>* prev = nullptr;

    while (node != nullptr) {
        if (node->key == key) {
            node->value = value;
            return;
        }
        prev = node;
        node = node->next;
    }

    HashNode<K, V>* newNode = new HashNode<K, V>(key, value);
    if (prev == nullptr) {
        table[index] = newNode;
    } else {
        prev->next = newNode;
    }
    ++sizeCount;
}

template<typename K, typename V>
bool HashMapT<K, V>::get(const K& key, V& value) const {
    size_t index = hash(key);
    HashNode<K, V>* node = table[index];
    while (node != nullptr) {
        if (node->key == key) {
            value = node->value;
            return true;
        }
        node = node->next;
    }
    return false;
}

template<typename K, typename V>
bool HashMapT<K, V>::remove(const K& key) {
    size_t index = hash(key);
    HashNode<K, V>* node = table[index];
    HashNode<K, V>* prev = nullptr;

    while (node != nullptr) {
        if (node->key == key) {
            if (prev == nullptr) {
                table[index] = node->next;
            } else {
                prev->next = node->next;
            }
            delete node;
            --sizeCount;
            return true;
        }
        prev = node;
        node = node->next;
    }
    return false;
}

template<typename K, typename V>
bool HashMapT<K, V>::contains(const K& key) const {
    V temp;
    return get(key, temp);
}

template<typename K, typename V>
void HashMapT<K, V>::clear() {
    for (size_t i = 0; i < capacity; ++i) {
        HashNode<K, V>* node = table[i];
        while (node != nullptr) {
            HashNode<K, V>* next = node->next;
            delete node;
            node = next;
        }
        table[i] = nullptr;
    }
    sizeCount = 0;
}

template<typename K, typename V>
size_t HashMapT<K, V>::size() const {
    return sizeCount;
}

// Реализация Iterator
template<typename K, typename V>
HashMapT<K, V>::Iterator::Iterator(HashMapT<K, V>* m, size_t b, HashNode<K, V>* n)
    : map(m), bucket(b), node(n) {
    if (node == nullptr && map != nullptr) {
        // Найти первый непустой bucket
        for (; bucket < map->capacity && map->table[bucket] == nullptr; ++bucket) {}
        if (bucket < map->capacity) {
            node = map->table[bucket];
        }
    }
}

template<typename K, typename V>
bool HashMapT<K, V>::Iterator::operator!=(const Iterator& other) const {
    return node != other.node || bucket != other.bucket;
}

template<typename K, typename V>
typename HashMapT<K, V>::Iterator& HashMapT<K, V>::Iterator::operator++() {
    if (node) {
        node = node->next;
        if (!node) {
            ++bucket;
            for (; bucket < map->capacity && map->table[bucket] == nullptr; ++bucket) {}
            if (bucket < map->capacity) {
                node = map->table[bucket];
            }
        }
    }
    return *this;
}

template<typename K, typename V>
std::pair<K, V> HashMapT<K, V>::Iterator::operator*() const {
    return std::make_pair(node->key, node->value);
}

// Реализация ConstIterator
template<typename K, typename V>
HashMapT<K, V>::ConstIterator::ConstIterator(const HashMapT<K, V>* m, size_t b, const HashNode<K, V>* n)
    : map(m), bucket(b), node(n) {
    if (node == nullptr && map != nullptr) {
        // Найти первый непустой bucket
        for (; bucket < map->capacity && map->table[bucket] == nullptr; ++bucket) {}
        if (bucket < map->capacity) {
            node = map->table[bucket];
        }
    }
}

template<typename K, typename V>
bool HashMapT<K, V>::ConstIterator::operator!=(const ConstIterator& other) const {
    return node != other.node || bucket != other.bucket;
}

template<typename K, typename V>
typename HashMapT<K, V>::ConstIterator& HashMapT<K, V>::ConstIterator::operator++() {
    if (node) {
        node = node->next;
        if (!node) {
            ++bucket;
            for (; bucket < map->capacity && map->table[bucket] == nullptr; ++bucket) {}
            if (bucket < map->capacity) {
                node = map->table[bucket];
            }
        }
    }
    return *this;
}

template<typename K, typename V>
std::pair<K, V> HashMapT<K, V>::ConstIterator::operator*() const {
    return std::make_pair(node->key, node->value);
}

// Методы begin() и end()
template<typename K, typename V>
typename HashMapT<K, V>::Iterator HashMapT<K, V>::begin() {
    return Iterator(this, 0, nullptr);
}

template<typename K, typename V>
typename HashMapT<K, V>::Iterator HashMapT<K, V>::end() {
    return Iterator(this, capacity, nullptr);
}

template<typename K, typename V>
typename HashMapT<K, V>::ConstIterator HashMapT<K, V>::begin() const {
    return ConstIterator(this, 0, nullptr);
}

template<typename K, typename V>
typename HashMapT<K, V>::ConstIterator HashMapT<K, V>::end() const {
    return ConstIterator(this, capacity, nullptr);
}

#endif // HASH_TT_H