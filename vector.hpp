#pragma once

#include "memory.hpp"
#include <initializer_list>
using namespace qlib;

namespace vector {
class out_of_range final : public exception {
public:
    char const* what() const noexcept override { return "out of range"; }
};

template <class T>
struct vector_traits final : public object {
    using value_type = T;
    using pointer = value_type*;
    using const_pointer = value_type const*;
    using reference = value_type&;
    using const_reference = value_type const&;
};

template <class T, class Allocator = new_allocator_t>
class value final : public Allocator::reference {
public:
    using base = typename Allocator::reference;
    using self = value;
    using allocator_type = Allocator;
    using traits_type = vector_traits<T>;
    using value_type = typename traits_type::value_type;
    using pointer = typename traits_type::pointer;
    using const_pointer = typename traits_type::const_pointer;
    using reference = typename traits_type::reference;
    using const_reference = typename traits_type::const_reference;
    using iterator = pointer;
    using const_iterator = const_pointer;
    using size_type = uint32_t;
    static constexpr size_type npos = size_type(-1);

protected:
    value_type* _impl{nullptr};
    size_type _size{0u};
    size_type _capacity{0u};
    // size_type _count{0u};

    NODISCARD INLINE allocator_type& _allocator() noexcept {
        using reference = typename allocator_type::reference;
        return static_cast<reference&>(*this);
    }
    NODISCARD INLINE allocator_type const& _allocator() const noexcept {
        using reference = typename allocator_type::reference;
        return static_cast<reference&>(*this);
    }

    INLINE void _update_capacity(size_type capacity) {
        auto impl = _allocator().template allocate<value_type>(capacity);
        // ++_count;
        if CONSTEXPR (is_trivially_copyable_v<value_type>) {
            __builtin_memmove(impl, _impl, _size * sizeof(value_type));
        } else {
            for (size_type i = 0; i < _size; ++i) {
                _allocator().construct(impl + i, move(_impl[i]));
                _allocator().destroy(_impl + i);
            }
        }
        _allocator().template deallocate<value_type>(_impl, _capacity);
        _impl = impl;
        _capacity = capacity;
    }

public:
    INLINE constexpr value() noexcept(is_nothrow_constructible_v<base>) = default;

    INLINE constexpr explicit value(allocator_type& allocator) noexcept(
        is_nothrow_constructible_v<base>)
            : base(allocator) {}

    INLINE constexpr explicit value(size_type capacity) noexcept(is_nothrow_constructible_v<base>)
            : _capacity(capacity) {
        _impl = _allocator().template allocate<value_type>(capacity);
    }

    INLINE constexpr explicit value(size_type capacity, allocator_type& allocator) noexcept(
        is_nothrow_constructible_v<base>)
            : base(allocator), _capacity(capacity) {
        _impl = _allocator().template allocate<value_type>(capacity);
    }

    INLINE value(value const& other) : base(other), _size(other._size), _capacity(other._capacity) {
        if (likely(_size > 0)) {
            _impl = _allocator().template allocate<value_type>(_capacity);
            if CONSTEXPR (is_trivially_copyable_v<value_type>) {
                __builtin_memmove(_impl, other._impl, _size * sizeof(value_type));
            } else {
                size_type i = 0;
                try {
                    for (; i < _size; ++i) {
                        _allocator().construct(_impl + i, other._impl[i]);
                    }
                } catch (...) {
                    for (size_type j = 0; j < i; ++j) {
                        _allocator().destroy(_impl + j);
                    }
                    _allocator().template deallocate<value_type>(_impl, _size);
                    _impl = nullptr;
                    _size = 0;
                    _capacity = 0;
                    throw;
                }
            }
        }
    }

INLINE explicit value(size_type n, const value_type& val) 
        : base(), _impl(nullptr), _size(0), _capacity(0) 
    {
        if (n == 0) return;
        _capacity = n;
        _impl = _allocator().template allocate<value_type>(n);

        size_type i = 0;
        try {
            for (; i < n; ++i) {
                _allocator().construct(_impl + i, val);
            }
            _size = n;
        } catch (...) {
            for (size_type j = 0; j < i; ++j)
                _allocator().destroy(_impl + j);
            _allocator().template deallocate<value_type>(_impl, n);
            throw;
        }
    }

    INLINE ~value() noexcept(is_nothrow_destructible_v<allocator_type>) {
        destroy(_size);
        _allocator().template deallocate<value_type>(_impl, _capacity);
        _impl = nullptr;
        _size = 0;
        _capacity = 0;
    }

    INLINE self& operator=(self const& other) noexcept(is_nothrow_constructible_v<base>) {
        if (likely(this != &other)) {
            this->~value();
            new (this) self(other);
        }
        return *this;
    }

    INLINE self& operator=(self&& other) noexcept {
        this->~value();
        new (this) self(move(other));
        return *this;
    }

    INLINE constexpr void destroy(size_type begin, size_type end) noexcept {
        if (begin >= end) return;

        if (end > _size) end = _size;

        for (size_type i = begin; i < end; ++i) {
            _allocator().destroy(_impl + i);
        }
    }

    INLINE constexpr void reserve(size_type capacity) noexcept {
        if (unlikely(capacity > _capacity)) {
            _update_capacity(capacity);
        }
    }

    INLINE constexpr void clear() noexcept {  
        destroy(_size);
        _size = 0;  
    }

    INLINE constexpr void resize(size_type new_size) noexcept {
        if (new_size < _size) {
            destroy(new_size, _size);
            _size = new_size;

        } else if (new_size > _size) {
            if (new_size > _capacity) {
                reserve(new_size);          
            }

            for (size_type i = _size; i < new_size; ++i) {
                _allocator().construct(_impl + i);  
            }
            _size = new_size;
        }
    }

    INLINE constexpr void swap(self& other) noexcept {
        if (this == &other) return;

        self temp = move(*this);
        *this = move(other);
        other = move(temp);
    }

    INLINE constexpr iterator insert(iterator pos, const value_type& val) {
        size_type index = pos - begin();

        if (_size == _capacity) {
            reserve(_size * 2 + 1);
        }

        for (size_type i = _size; i > index; --i) {
            _allocator().construct(_impl + i, move(_impl[i - 1]));
        }

        destroy(index, index + 1);
        _allocator().construct(_impl + index, val);

        ++_size;

        return begin() + index;
    }

    INLINE constexpr iterator insert(iterator pos, size_type n, const value_type& val) {
        if (n == 0) return pos;

        size_type index = pos - begin();   

        if (_size + n > _capacity) {
            reserve(_size + n);           
        }

        if (index < _size) {
            for (size_type i = _size; i > index; --i) {
                _allocator().construct(_impl + i + n - 1, move(_impl[i - 1]));
            }
            destroy(index, _size);
        }

        for (size_type i = 0; i < n; ++i) {
            _allocator().construct(_impl + index + i, val);
        }

        _size += n;

        return begin() + index;   
    }

    INLINE constexpr iterator erase(int pos) noexcept {
        return erase(begin() + pos, begin() + pos + 1);
    }

    INLINE constexpr iterator erase(iterator pos) noexcept {
        return erase(pos, pos + 1);
    }

    INLINE constexpr iterator erase(iterator first, iterator last) noexcept {
        size_type n = last - first;

        for (iterator i = last; i != end(); ++i) {
            *(first + (i - last)) = move(*i);
        }

        destroy(_size - n, _size);
        _size -= n;

        return first;
    }


    INLINE constexpr pointer data() noexcept { return _impl; }
    INLINE constexpr const_pointer data() const noexcept { return _impl; }
    INLINE constexpr size_type size() const noexcept { return _size; }
    INLINE constexpr size_type capacity() const noexcept { return _capacity; }
    INLINE constexpr bool empty() const noexcept { return size() == 0; }
    INLINE constexpr explicit operator bool() const noexcept { return !empty(); }

    INLINE constexpr iterator begin() noexcept { return _impl; }
    INLINE constexpr iterator end() noexcept { return _impl + _size; }
    INLINE constexpr const_iterator begin() const noexcept { return _impl; }
    INLINE constexpr const_pointer end() const noexcept { return _impl + _size; }

    INLINE constexpr void destroy(size_type end) noexcept { destroy(0, end); }

    INLINE constexpr reference operator[](size_type index) { return _impl[index]; }

    INLINE constexpr const_reference operator[](size_type index) const {
        return const_cast<self&>(*this)[index];
    }

    INLINE constexpr reference front() { return _impl[0]; }
    INLINE constexpr reference back() { return _impl[_size - 1]; }
    INLINE constexpr const_reference front() const { return const_cast<self&>(*this).front(); }
    INLINE constexpr const_reference back() const { return const_cast<self&>(*this).back(); }

    template <class... Args>
    INLINE constexpr void emplace_back(Args&&... args) noexcept(
        is_nothrow_constructible_v<value_type, Args...>) {
        size_type capacity = _size + 1u;
        if (unlikely(capacity > _capacity)) {
            capacity = capacity * 2u;
            _update_capacity(capacity);
        }
        _allocator().construct(_impl + _size, forward<Args>(args)...);
        ++_size;
    }

    template <class... Args>
    INLINE constexpr void push_back(Args&&... args) noexcept(
        is_nothrow_constructible_v<value_type, Args...>) {
        emplace_back(forward<Args>(args)...);
    }

    INLINE constexpr void pop_back() noexcept(is_nothrow_destructible_v<value_type>) {
        if (likely(_size > 0)) {
            destroy(_size - 1, _size);
            --_size;
        }
    }
};
};
template <class T, class Allocator = new_allocator_t>
using vector_t = vector::value<T, Allocator>;

