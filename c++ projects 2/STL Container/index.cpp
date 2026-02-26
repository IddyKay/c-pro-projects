// ============================================================================
// PROJECT 2: CUSTOM STL VECTOR IMPLEMENTATION
// Features: Full STL compliance, exception safety, allocator support, optimizations
// ============================================================================

#include <memory>
#include <algorithm>
#include <stdexcept>
#include <iterator>
#include <type_traits>

template<typename T, typename Allocator = std::allocator<T>>
class CustomVector {
public:
    using value_type = T;
    using allocator_type = Allocator;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    
    // Iterator implementation
    template<typename VectorType, typename PointerType, typename ReferenceType>
    class IteratorImpl {
    public:
        using iterator_category = std::random_access_iterator_tag;
        using value_type = typename VectorType::value_type;
        using difference_type = typename VectorType::difference_type;
        using pointer = PointerType;
        using reference = ReferenceType;
        
        IteratorImpl() : ptr(nullptr) {}
        explicit IteratorImpl(PointerType p) : ptr(p) {}
        
        reference operator*() const { return *ptr; }
        pointer operator->() const { return ptr; }
        reference operator[](difference_type n) const { return ptr[n]; }
        
        IteratorImpl& operator++() { ++ptr; return *this; }
        IteratorImpl operator++(int) { IteratorImpl tmp(*this); ++ptr; return tmp; }
        IteratorImpl& operator--() { --ptr; return *this; }
        IteratorImpl operator--(int) { IteratorImpl tmp(*this); --ptr; return tmp; }
        
        IteratorImpl& operator+=(difference_type n) { ptr += n; return *this; }
        IteratorImpl& operator-=(difference_type n) { ptr -= n; return *this; }
        
        IteratorImpl operator+(difference_type n) const { return IteratorImpl(ptr + n); }
        IteratorImpl operator-(difference_type n) const { return IteratorImpl(ptr - n); }
        difference_type operator-(const IteratorImpl& other) const { return ptr - other.ptr; }
        
        bool operator==(const IteratorImpl& other) const { return ptr == other.ptr; }
        bool operator!=(const IteratorImpl& other) const { return !(*this == other); }
        bool operator<(const IteratorImpl& other) const { return ptr < other.ptr; }
        bool operator>(const IteratorImpl& other) const { return ptr > other.ptr; }
        bool operator<=(const IteratorImpl& other) const { return ptr <= other.ptr; }
        bool operator>=(const IteratorImpl& other) const { return ptr >= other.ptr; }
        
    private:
        PointerType ptr;
        friend class CustomVector;
    };
    
    using iterator = IteratorImpl<CustomVector, T*, T&>;
    using const_iterator = IteratorImpl<const CustomVector, const T*, const T&>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    
    // Constructors
    CustomVector() noexcept(noexcept(Allocator())) 
        : alloc(Allocator()), data(nullptr), sz(0), cap(0) {}
    
    explicit CustomVector(const Allocator& a) noexcept
        : alloc(a), data(nullptr), sz(0), cap(0) {}
    
    explicit CustomVector(size_type n, const Allocator& a = Allocator())
        : alloc(a), data(nullptr), sz(0), cap(0) {
        resize(n);
    }
    
    CustomVector(size_type n, const T& value, const Allocator& a = Allocator())
        : alloc(a), data(nullptr), sz(0), cap(0) {
        assign(n, value);
    }
    
    template<typename InputIt>
    CustomVector(InputIt first, InputIt last, const Allocator& a = Allocator())
        : alloc(a), data(nullptr), sz(0), cap(0) {
        assign(first, last);
    }
    
    CustomVector(std::initializer_list<T> init, const Allocator& a = Allocator())
        : alloc(a), data(nullptr), sz(0), cap(0) {
        assign(init);
    }
    
    CustomVector(const CustomVector& other)
        : alloc(std::allocator_traits<Allocator>::select_on_container_copy_construction(other.alloc)),
          data(nullptr), sz(0), cap(0) {
        reserve(other.sz);
        for (size_type i = 0; i < other.sz; ++i) {
            std::allocator_traits<Allocator>::construct(alloc, data + i, other.data[i]);
        }
        sz = other.sz;
    }
    
    CustomVector(CustomVector&& other) noexcept
        : alloc(std::move(other.alloc)), data(other.data), sz(other.sz), cap(other.cap) {
        other.data = nullptr;
        other.sz = 0;
        other.cap = 0;
    }
    
    ~CustomVector() {
        clear();
        if (data) {
            std::allocator_traits<Allocator>::deallocate(alloc, data, cap);
        }
    }
    
    // Assignment operators
    CustomVector& operator=(const CustomVector& other) {
        if (this != &other) {
            if constexpr (std::allocator_traits<Allocator>::propagate_on_container_copy_assignment::value) {
                if (alloc != other.alloc) {
                    clear();
                    if (data) {
                        std::allocator_traits<Allocator>::deallocate(alloc, data, cap);
                        data = nullptr;
                        cap = 0;
                    }
                    alloc = other.alloc;
                }
            }
            assign(other.begin(), other.end());
        }
        return *this;
    }
    
    CustomVector& operator=(CustomVector&& other) noexcept(
        std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value ||
        std::allocator_traits<Allocator>::is_always_equal::value)
    {
        if (this != &other) {
            clear();
            if (data) {
                std::allocator_traits<Allocator>::deallocate(alloc, data, cap);
            }
            
            if constexpr (std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value) {
                alloc = std::move(other.alloc);
            }
            
            data = other.data;
            sz = other.sz;
            cap = other.cap;
            
            other.data = nullptr;
            other.sz = 0;
            other.cap = 0;
        }
        return *this;
    }
    
    CustomVector& operator=(std::initializer_list<T> ilist) {
        assign(ilist);
        return *this;
    }
    
    // Element access
    reference at(size_type pos) {
        if (pos >= sz) throw std::out_of_range("CustomVector::at");
        return data[pos];
    }
    
    const_reference at(size_type pos) const {
        if (pos >= sz) throw std::out_of_range("CustomVector::at");
        return data[pos];
    }
    
    reference operator[](size_type pos) { return data[pos]; }
    const_reference operator[](size_type pos) const { return data[pos]; }
    
    reference front() { return data[0]; }
    const_reference front() const { return data[0]; }
    reference back() { return data[sz - 1]; }
    const_reference back() const { return data[sz - 1]; }
    
    T* data_ptr() noexcept { return data; }
    const T* data_ptr() const noexcept { return data; }
    
    // Iterators
    iterator begin() noexcept { return iterator(data); }
    const_iterator begin() const noexcept { return const_iterator(data); }
    const_iterator cbegin() const noexcept { return const_iterator(data); }
    
    iterator end() noexcept { return iterator(data + sz); }
    const_iterator end() const noexcept { return const_iterator(data + sz); }
    const_iterator cend() const noexcept { return const_iterator(data + sz); }
    
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    
    // Capacity
    bool empty() const noexcept { return sz == 0; }
    size_type size() const noexcept { return sz; }
    size_type max_size() const noexcept { 
        return std::allocator_traits<Allocator>::max_size(alloc); 
    }
    
    void reserve(size_type new_cap) {
        if (new_cap > cap) {
            reallocate(new_cap);
        }
    }
    
    size_type capacity() const noexcept { return cap; }
    
    void shrink_to_fit() {
        if (sz < cap) {
            reallocate(sz);
        }
    }
    
    // Modifiers
    void clear() noexcept {
        for (size_type i = 0; i < sz; ++i) {
            std::allocator_traits<Allocator>::destroy(alloc, data + i);
        }
        sz = 0;
    }
    
    iterator insert(const_iterator pos, const T& value) {
        return insert(pos, 1, value);
    }
    
    iterator insert(const_iterator pos, T&& value) {
        difference_type offset = pos - cbegin();
        emplace(cbegin() + offset, std::move(value));
        return begin() + offset;
    }
    
    iterator insert(const_iterator pos, size_type count, const T& value) {
        if (count == 0) return begin() + (pos - cbegin());
        
        difference_type offset = pos - cbegin();
        if (sz + count > cap) {
            size_type new_cap = std::max(cap * 2, sz + count);
            pointer new_data = std::allocator_traits<Allocator>::allocate(alloc, new_cap);
            
            // Move elements before insertion point
            for (size_type i = 0; i < static_cast<size_type>(offset); ++i) {
                std::allocator_traits<Allocator>::construct(alloc, new_data + i, std::move(data[i]));
            }
            
            // Insert new elements
            for (size_type i = 0; i < count; ++i) {
                std::allocator_traits<Allocator>::construct(alloc, new_data + offset + i, value);
            }
            
            // Move elements after insertion point
            for (size_type i = offset; i < sz; ++i) {
                std::allocator_traits<Allocator>::construct(alloc, new_data + i + count, std::move(data[i]));
            }
            
            // Destroy old elements and deallocate
            for (size_type i = 0; i < sz; ++i) {
                std::allocator_traits<Allocator>::destroy(alloc, data + i);
            }
            if (data) {
                std::allocator_traits<Allocator>::deallocate(alloc, data, cap);
            }
            
            data = new_data;
            cap = new_cap;
        } else {
            // Shift elements to the right
            for (size_type i = sz; i > static_cast<size_type>(offset); --i) {
                std::allocator_traits<Allocator>::construct(alloc, data + i + count - 1, std::move(data[i - 1]));
                std::allocator_traits<Allocator>::destroy(alloc, data + i - 1);
            }
            
            // Insert new elements
            for (size_type i = 0; i < count; ++i) {
                std::allocator_traits<Allocator>::construct(alloc, data + offset + i, value);
            }
        }
        
        sz += count;
        return begin() + offset;
    }
    
    template<typename InputIt>
    iterator insert(const_iterator pos, InputIt first, InputIt last) {
        difference_type offset = pos - cbegin();
        for (; first != last; ++first) {
            emplace(begin() + offset, *first);
            ++offset;
        }
        return begin() + (pos - cbegin());
    }
    
    template<typename... Args>
    iterator emplace(const_iterator pos, Args&&... args) {
        difference_type offset = pos - cbegin();
        
        if (sz >= cap) {
            reserve(cap == 0 ? 1 : cap * 2);
        }
        
        // Shift elements
        for (size_type i = sz; i > static_cast<size_type>(offset); --i) {
            std::allocator_traits<Allocator>::construct(alloc, data + i, std::move(data[i - 1]));
            std::allocator_traits<Allocator>::destroy(alloc, data + i - 1);
        }
        
        std::allocator_traits<Allocator>::construct(alloc, data + offset, std::forward<Args>(args)...);
        ++sz;
        return begin() + offset;
    }
    
    iterator erase(const_iterator pos) {
        return erase(pos, pos + 1);
    }
    
    iterator erase(const_iterator first, const_iterator last) {
        if (first == last) return begin() + (first - cbegin());
        
        difference_type start = first - cbegin();
        difference_type count = last - first;
        
        // Destroy elements to be erased
        for (difference_type i = 0; i < count; ++i) {
            std::allocator_traits<Allocator>::destroy(alloc, data + start + i);
        }
        
        // Move remaining elements
        for (size_type i = start + count; i < sz; ++i) {
            std::allocator_traits<Allocator>::construct(alloc, data + i - count, std::move(data[i]));
            std::allocator_traits<Allocator>::destroy(alloc, data + i);
        }
        
        sz -= count;
        return begin() + start;
    }
    
    void push_back(const T& value) {
        if (sz >= cap) {
            reserve(cap == 0 ? 1 : cap * 2);
        }
        std::allocator_traits<Allocator>::construct(alloc, data + sz, value);
        ++sz;
    }
    
    void push_back(T&& value) {
        if (sz >= cap) {
            reserve(cap == 0 ? 1 : cap * 2);
        }
        std::allocator_traits<Allocator>::construct(alloc, data + sz, std::move(value));
        ++sz;
    }
    
    template<typename... Args>
    reference emplace_back(Args&&... args) {
        if (sz >= cap) {
            reserve(cap == 0 ? 1 : cap * 2);
        }
        std::allocator_traits<Allocator>::construct(alloc, data + sz, std::forward<Args>(args)...);
        ++sz;
        return back();
    }
    
    void pop_back() {
        if (sz > 0) {
            --sz;
            std::allocator_traits<Allocator>::destroy(alloc, data + sz);
        }
    }
    
    void resize(size_type count) {
        resize(count, T());
    }
    
    void resize(size_type count, const value_type& value) {
        if (count < sz) {
            for (size_type i = count; i < sz; ++i) {
                std::allocator_traits<Allocator>::destroy(alloc, data + i);
            }
        } else if (count > sz) {
            reserve(count);
            for (size_type i = sz; i < count; ++i) {
                std::allocator_traits<Allocator>::construct(alloc, data + i, value);
            }
        }
        sz = count;
    }
    
    void swap(CustomVector& other) noexcept(
        std::allocator_traits<Allocator>::propagate_on_container_swap::value ||
        std::allocator_traits<Allocator>::is_always_equal::value)
    {
        using std::swap;
        if constexpr (std::allocator_traits<Allocator>::propagate_on_container_swap::value) {
            swap(alloc, other.alloc);
        }
        swap(data, other.data);
        swap(sz, other.sz);
        swap(cap, other.cap);
    }
    
    // Assignment helpers
    template<typename InputIt>
    void assign(InputIt first, InputIt last) {
        clear();
        for (; first != last; ++first) {
            push_back(*first);
        }
    }
    
    void assign(size_type count, const T& value) {
        clear();
        resize(count, value);
    }
    
    void assign(std::initializer_list<T> ilist) {
        assign(ilist.begin(), ilist.end());
    }
    
    allocator_type get_allocator() const noexcept { return alloc; }
    
private:
    void reallocate(size_type new_cap) {
        pointer new_data = std::allocator_traits<Allocator>::allocate(alloc, new_cap);
        
        // Move elements
        for (size_type i = 0; i < sz; ++i) {
            std::allocator_traits<Allocator>::construct(alloc, new_data + i, std::move(data[i]));
            std::allocator_traits<Allocator>::destroy(alloc, data + i);
        }
        
        if (data) {
            std::allocator_traits<Allocator>::deallocate(alloc, data, cap);
        }
        
        data = new_data;
        cap = new_cap;
    }
    
    Allocator alloc;
    pointer data;
    size_type sz;
    size_type cap;
};
