// src/policy/policy_chain.cpp — YOU IMPLEMENT. Spec §5.3.

#include "policy/policy_chain.h"

#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child) {
    if (child == nullptr) return false;
    children_.push_back(std::move(child));
    return true;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest& req) {
    if (children_.empty()) {
        return Decision::deny("no policies in the chain, so deny by default", name());
    }

    Decision ask;
    bool got_ask = false;
    for (const auto& child : children_) {
        Decision d = child->evaluate(req);
        if (d.kind == Decision::Kind::Deny) {
            return d;   // first deny wins, dont check the rest
        }
        if (d.kind == Decision::Kind::Ask && !got_ask) {
            ask = d;   // keep only the first ask
            got_ask = true;
        }
    }

    if (got_ask) return ask;
    return Decision::allow("every policy allowed it", name());
}
