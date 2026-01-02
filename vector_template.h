#ifndef VECTOR_TEMPLATE_H
#define VECTOR_TEMPLATE_H

#include <stdexcept>
#include <utility>  // Для std::move

template<typename T>
class TVector {
private:
    T* data;
    size_t vec_size;
    size_t vec_capacity;

    void resize(size_t new_capacity) {
        if (new_capacity <= vec_capacity) return;
        
        T* new_data = new T[new_capacity];
        for (size_t i = 0; i < vec_size; i++) {
            new_data[i] = std::move(data[i]);  // Используем перемещение
        }
        
        delete[] data;
        data = new_data;
        vec_capacity = new_capacity;
    }

public:
    TVector() : data(nullptr), vec_size(0), vec_capacity(0) {}
    
    // Конструктор перемещения
    TVector(TVector&& other) noexcept 
        : data(other.data), vec_size(other.vec_size), vec_capacity(other.vec_capacity) {
        other.data = nullptr;
        other.vec_size = 0;
        other.vec_capacity = 0;
    }
    
    // Конструктор копирования (только для копируемых типов)
    TVector(const TVector& other) : vec_size(other.vec_size), vec_capacity(other.vec_capacity) {
        data = new T[vec_capacity];
        for (size_t i = 0; i < vec_size; i++) {
            data[i] = other.data[i];  // Будет работать только для копируемых типов
        }
    }
    
    ~TVector() {
        delete[] data;
    }
    
    // Метод push_back с поддержкой перемещения
    void push_back(const T& value) {
        if (vec_size >= vec_capacity) {
            resize(vec_capacity == 0 ? 4 : vec_capacity * 2);
        }
        data[vec_size] = value;  // Копирование
        vec_size++;
    }
    
    void push_back(T&& value) {  // Перегрузка для rvalue-ссылок
        if (vec_size >= vec_capacity) {
            resize(vec_capacity == 0 ? 4 : vec_capacity * 2);
        }
        data[vec_size] = std::move(value);  // Перемещение
        vec_size++;
    }
    
    // Остальные методы остаются прежними
    void pop_back() {
        if (vec_size > 0) {
            vec_size--;
        }
    }
    
    T& at(size_t index) {
        if (index >= vec_size) {
            throw std::out_of_range("Vector index out of range");
        }
        return data[index];
    }
    
    const T& at(size_t index) const {
        if (index >= vec_size) {
            throw std::out_of_range("Vector index out of range");
        }
        return data[index];
    }
    
    T& operator[](size_t index) {
        return data[index];
    }
    
    const T& operator[](size_t index) const {
        return data[index];
    }
    
    size_t size() const {
        return vec_size;
    }
    
    void clear() {
        vec_size = 0;
    }
    
    bool empty() const {
        return vec_size == 0;
    }
    
    // Оператор присваивания с перемещением
    TVector& operator=(TVector&& other) noexcept {
        if (this != &other) {
            delete[] data;
            data = other.data;
            vec_size = other.vec_size;
            vec_capacity = other.vec_capacity;
            
            other.data = nullptr;
            other.vec_size = 0;
            other.vec_capacity = 0;
        }
        return *this;
    }
    
    // Оператор присваивания с копированием
    TVector& operator=(const TVector& other) {
        if (this != &other) {
            delete[] data;
            
            vec_size = other.vec_size;
            vec_capacity = other.vec_capacity;
            data = new T[vec_capacity];
            
            for (size_t i = 0; i < vec_size; i++) {
                data[i] = other.data[i];
            }
        }
        return *this;
    }
};

#endif