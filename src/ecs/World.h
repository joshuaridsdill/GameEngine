#pragma once
#include <cstdint>
#include <memory>
#include <typeindex>
#include <unordered_map>
#include <vector>
#include <functional>
#include <cassert>

namespace eng {

using Entity = uint32_t;
constexpr Entity NullEntity = 0;

// Simple sparse-set ECS. Good enough for most games; swap internals later without changing the API.
class IPool {
public:
    virtual ~IPool() = default;
    virtual void Remove(Entity e) = 0;
};

template <typename T>
class Pool : public IPool {
public:
    T& Add(Entity e, T value) {
        if (Has(e)) { data_[sparse_[e]] = std::move(value); return data_[sparse_[e]]; }
        if (e >= sparse_.size()) sparse_.resize(e + 1, -1);
        sparse_[e] = (int)data_.size();
        entities_.push_back(e);
        data_.push_back(std::move(value));
        return data_.back();
    }
    bool Has(Entity e) const { return e < sparse_.size() && sparse_[e] >= 0; }
    T& Get(Entity e) { assert(Has(e)); return data_[sparse_[e]]; }
    void Remove(Entity e) override {
        if (!Has(e)) return;
        int idx = sparse_[e];
        Entity last = entities_.back();
        data_[idx] = std::move(data_.back());
        entities_[idx] = last;
        sparse_[last] = idx;
        data_.pop_back();
        entities_.pop_back();
        sparse_[e] = -1;
    }
    std::vector<Entity>& Entities() { return entities_; }
    std::vector<T>& Data() { return data_; }
private:
    std::vector<int> sparse_;
    std::vector<Entity> entities_;
    std::vector<T> data_;
};

class World {
public:
    Entity Create() { ++next_; alive_.push_back(next_); return next_; }
    void Destroy(Entity e) {
        for (auto& [_, p] : pools_) p->Remove(e);
        for (size_t i = 0; i < alive_.size(); i++)
            if (alive_[i] == e) { alive_[i] = alive_.back(); alive_.pop_back(); break; }
    }
    size_t Count() const { return alive_.size(); }

    template <typename T> T& Add(Entity e, T value = {}) { return GetPool<T>().Add(e, std::move(value)); }
    template <typename T> bool Has(Entity e) { return GetPool<T>().Has(e); }
    template <typename T> T& Get(Entity e) { return GetPool<T>().Get(e); }
    template <typename T> void Remove(Entity e) { GetPool<T>().Remove(e); }

    // Iterate all entities that have every listed component: world.Each<A,B>([](Entity e, A& a, B& b){...});
    template <typename First, typename... Rest, typename Fn>
    void Each(Fn&& fn) {
        auto entities = GetPool<First>().Entities(); // copy: safe if fn adds/removes
        for (Entity e : entities) {
            if (!GetPool<First>().Has(e)) continue;
            if ((GetPool<Rest>().Has(e) && ...)) fn(e, GetPool<First>().Get(e), GetPool<Rest>().Get(e)...);
        }
    }

private:
    template <typename T> Pool<T>& GetPool() {
        auto key = std::type_index(typeid(T));
        auto it = pools_.find(key);
        if (it == pools_.end()) it = pools_.emplace(key, std::make_unique<Pool<T>>()).first;
        return static_cast<Pool<T>&>(*it->second);
    }
    Entity next_ = 0;
    std::vector<Entity> alive_;
    std::unordered_map<std::type_index, std::unique_ptr<IPool>> pools_;
};

} // namespace eng
