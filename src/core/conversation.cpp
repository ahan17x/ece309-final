#include "core/conversation.h"
#include <stdexcept>
#include <string>
#include <utility>

Conversation::Conversation() {}

Conversation::~Conversation() {
    delete[] data_;
}

Conversation::Conversation(const Conversation& other) {
    if (other.size_ == 0) return;
    data_ = new Message[other.size_];
    capacity_ = other.size_;
    for (std::size_t i = 0; i < other.size_; i++) {
        data_[i] = other.data_[i];
    }
    size_ = other.size_;
}

Conversation& Conversation::operator=(const Conversation& other) {
    if (this == &other) return *this;

    Message* copy = nullptr;
    if (other.size_ > 0) {
        copy = new Message[other.size_];
        for (std::size_t i = 0; i < other.size_; i++) {
            copy[i] = other.data_[i];
        }
    }
    delete[] data_;
    data_ = copy;
    size_ = other.size_;
    capacity_ = other.size_;
    return *this;
}

Conversation::Conversation(Conversation&& other) noexcept {
    data_ = other.data_;
    size_ = other.size_;
    capacity_ = other.capacity_;
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
}

Conversation& Conversation::operator=(Conversation&& other) noexcept {
    if (this == &other) return *this;
    delete[] data_;
    data_ = other.data_;
    size_ = other.size_;
    capacity_ = other.capacity_;
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
    return *this;
}

void Conversation::append(Message m) {
    if (size_ == capacity_) {
        std::size_t new_cap = 4;
        if (capacity_ > 0) new_cap = capacity_ * 2;

        Message* bigger = new Message[new_cap];
        for (std::size_t i = 0; i < size_; i++) {
            bigger[i] = std::move(data_[i]);
        }
        delete[] data_;
        data_ = bigger;
        capacity_ = new_cap;
    }
    data_[size_] = std::move(m);
    size_++;
}

std::size_t Conversation::size() const noexcept {
    return size_;
}

const Message& Conversation::at(std::size_t i) const {
    if (i >= size_) {
        throw std::out_of_range("Conversation::at: index " + std::to_string(i) + " is out of range");
    }
    return data_[i];
}

const Message* Conversation::begin() const noexcept {
    return data_;
}

const Message* Conversation::end() const noexcept {
    return data_ + size_;
}
