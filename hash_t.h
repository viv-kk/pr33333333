#ifndef HASHMAP_H
#define HASHMAP_H

#include <string>
#include "vector_template.h"
#include <utility>

template<typename K, typename V>
class HashNode {
public:
    K key;
    V value;
    HashNode* next;
    
    HashNode(const K& k, const V& v);
};

template<typename K = std::string, typename V = std::string>
class HashMapT {
private:
    HashNode<K, V>** table;
    size_t capacity;
    size_t sizeCount;
    double loadFactor;
    
    size_t hash(const K& key) const;
    void rehash();

public:
    HashMapT(size_t initialCapacity = 16, double lf = 0.75);
    ~HashMapT();
    
    void put(const K& key, const V& value);
    bool get(const K& key, V& value) const;
    bool remove(const K& key);
    bool contains(const K& key) const;
    void clear();
    size_t size() const;
    TVector<std::pair<K, V>> items() {
        TVector<std::pair<K, V>> result;
        for (auto it = begin(); it != end(); ++it) {
            result.push_back(*it);
        }
        return result;
    }
    
    // Для итерации
    class Iterator {
    private:
        HashMapT<K, V>* map;
        size_t bucket;
        HashNode<K, V>* node;
        
    public:
        Iterator(HashMapT<K, V>* m, size_t b, HashNode<K, V>* n);
        bool operator!=(const Iterator& other) const;
        Iterator& operator++();
        std::pair<K, V> operator*() const;
    };
    
    Iterator begin();
    Iterator end();
    
    // Вспомогательный метод для получения всех элементов
    class ItemsIterator {
    private:
        Iterator it;
        Iterator end_it;
        
    public:
        ItemsIterator(HashMapT<K, V>& map) : it(map.begin()), end_it(map.end()) {}
        bool hasNext() { return it != end_it; }
        std::pair<K, V> next() { 
            auto result = *it;
            ++it;
            return result;
        }
    };

    class ConstIterator {
    private:
        const HashMapT<K, V>* map;
        size_t bucket;
        const HashNode<K, V>* node;
        
    public:
        ConstIterator(const HashMapT<K, V>* m, size_t b, const HashNode<K, V>* n);
        bool operator!=(const ConstIterator& other) const;
        ConstIterator& operator++();
        std::pair<K, V> operator*() const;
        
        const K& first() const { return node->key; }
        const V& second() const { return node->value; }
    };
    
    ConstIterator begin() const;    // Константная версия
    ConstIterator end() const;      // Константная версия
    
    // Метод items() должен использовать константные итераторы
    TVector<std::pair<K, V>> items() const {
        TVector<std::pair<K, V>> result;
        
        // Простой обход всех элементов
        for (size_t i = 0; i < capacity; ++i) {
            HashNode<K, V>* current = table[i];
            while (current != nullptr) {
                result.push_back(std::make_pair(current->key, current->value));
                current = current->next;
            }
        }
        
        return result;
    }
};

#include "hash_tt.h"

#endif