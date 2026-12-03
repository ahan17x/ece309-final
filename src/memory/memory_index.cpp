// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"

#include <utility>

MemoryIndex::~MemoryIndex() {
    destroy(root_);
}

bool MemoryIndex::insert(MemoryRecord rec) {
    if (root_ == nullptr) {
        root_ = new Node{std::move(rec), nullptr, nullptr};
        count_++;
        return true;
    }

    Node* cur = root_;
    while (true) {
        if (rec.id == cur->rec.id) {
            return false;
        }
        if (rec.id < cur->rec.id) {
            if (cur->left == nullptr) {
                cur->left = new Node{std::move(rec), nullptr, nullptr};
                break;
            }
            cur = cur->left;
        } else {
            if (cur->right == nullptr) {
                cur->right = new Node{std::move(rec), nullptr, nullptr};
                break;
            }
            cur = cur->right;
        }
    }
    count_++;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    Node* cur = root_;
    while (cur != nullptr) {
        if (id == cur->rec.id) return &cur->rec;
        if (id < cur->rec.id) {
            cur = cur->left;
        } else {
            cur = cur->right;
        }
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    bool removed = false;
    root_ = remove_node(root_, id, &removed);
    if (removed) count_--;
    return removed;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    return height_of(root_);
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    in_order(root_, fn);
}

void MemoryIndex::clear() {
    destroy(root_);
    root_ = nullptr;
    count_ = 0;
}

void MemoryIndex::destroy(Node* n) {
    if (n == nullptr) return;
    destroy(n->left);
    destroy(n->right);
    delete n;
}

std::size_t MemoryIndex::height_of(const Node* n) {
    if (n == nullptr) return 0;
    std::size_t left_height = height_of(n->left);
    std::size_t right_height = height_of(n->right);
    if (left_height > right_height) return left_height + 1;
    return right_height + 1;
}

void MemoryIndex::in_order(const Node* n, const std::function<void(const MemoryRecord&)>& fn) {
    if (n == nullptr) return;
    in_order(n->left, fn);
    fn(n->rec);
    in_order(n->right, fn);
}

// returns the new root of this subtree so the parent can relink
MemoryIndex::Node* MemoryIndex::remove_node(Node* n, std::uint64_t id, bool* removed) {
    if (n == nullptr) return nullptr;

    if (id < n->rec.id) {
        n->left = remove_node(n->left, id, removed);
        return n;
    }
    if (id > n->rec.id) {
        n->right = remove_node(n->right, id, removed);
        return n;
    }

    *removed = true;

    if (n->left == nullptr && n->right == nullptr) {
        delete n;
        return nullptr;
    }
    if (n->left == nullptr) {
        Node* child = n->right;
        delete n;
        return child;
    }
    if (n->right == nullptr) {
        Node* child = n->left;
        delete n;
        return child;
    }
    // 2 kids, copy successor (min of right side) up then remove it from the right
    Node* successor = n->right;
    while (successor->left != nullptr) {
        successor = successor->left;
    }
    n->rec = successor->rec;
    n->right = remove_node(n->right, successor->rec.id, removed);
    return n;
}
