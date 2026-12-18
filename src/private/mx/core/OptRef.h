// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// The getter of every optional attribute and child element returns an OptRef.
// An element stores only the members that are present (see Pack.h), so there is
// not a std::optional that a getter could return a reference to. It could return
// a new std::optional, but that would copy the value, and some values are whole
// elements. So it returns an OptRef, which is a pointer to the value, or null
// when the value is absent. Rust would write Option<&T>.
//
// The comments in this file say more than is usual here. The ones that start
// with "C++ note" are meant for a programmer who does not write much C++.

#pragma once

#include <optional>
#include <utility>

// C++ note: undefined behavior, or UB. The standard says nothing about what a
// program does after UB, so a mistake may seem to work and then fail with
// another compiler or setting.
//
// C++ note: borrowing. An OptRef refers to memory that belongs to an element.
// If the element goes away first, the OptRef is left dangling: it points to
// memory that is no longer a value, and using it is UB. Rust's borrow checker
// rejects such a program. C++ compiles it.
//
// Clang can find some of these mistakes if a function is marked with the
// attribute [[clang::lifetimebound]]. It says that the result refers to the
// object the function was called on, like a lifetime in a Rust signature.
// Clang then warns about this, where makeStem returns a new Stem:
//
//   const auto x = makeStem().defaultX(); // the Stem is gone after this line
//
// This is a warning about simple cases and not a proof. Clang does not see
// that a setter can end a view, or that a reference taken from value()
// has outlived its element.
//
// GCC and MSVC do not know this attribute and could warn about it, so for them
// the macro is empty.

// Marks a member function whose result refers to the object it was called on, or
// a parameter that the result refers to.
#if defined(__clang__) && __has_cpp_attribute(clang::lifetimebound)
#define MX_LIFETIMEBOUND [[clang::lifetimebound]]
#else
#define MX_LIFETIMEBOUND
#endif

namespace mx::core
{

/// A view of an attribute or a child element that may be absent. It reads like
/// std::optional, and every access is defined: an absent value reads as T's
/// default-constructed value, so nothing here throws.
///
/// The view borrows from the element it came from. Setting the member that it
/// shows ends the view, and so do destroying, moving or packing the element. On
/// an element that is packed, any setter ends it, because the setter opens the
/// element and that moves every member. Pack.h has the exact rules. To keep a
/// value longer, copy it or assign the view to a std::optional. Only the code
/// that stores the values can make a view of one.
template <typename T> class OptRef final
{
  public:
    // The name that std::optional uses for T. Code that works with both can
    // ask either one for its type.
    using value_type = T;

    /// An absent value.
    OptRef() noexcept = default;

    bool has_value() const noexcept
    {
        return m_value != nullptr;
    }

    // C++ note: explicit limits this conversion to places that ask for a bool,
    // such as `if (view)`. Without it, a mistake such as `int n = view;` would
    // compile and give 0 or 1.
    explicit operator bool() const noexcept
    {
        return m_value != nullptr;
    }

    // Following a null pointer is UB, so neither operator does that: both go
    // through value(), which always has something to refer to. std::optional
    // does not have this check, and * on an empty one is UB.

    const T &operator*() const noexcept
    {
        return value();
    }

    /// Never null.
    const T *operator->() const noexcept
    {
        return &value();
    }

    /// The value, or T's default value when it is absent.
    const T &value() const noexcept
    {
        return m_value ? *m_value : defaultValue();
    }

    // C++ note: std::move does not move anything. It marks an object as one
    // whose contents may be taken. That makes the compiler pick the move
    // constructor of T, if it has one, instead of the copy constructor.
    // `fallback` is a parameter that is about to go away, so its contents can
    // be taken. The object itself still exists and is destroyed as usual. Rust
    // moves by default, and C++ copies unless it is told otherwise.
    T value_or(T fallback) const
    {
        return m_value ? *m_value : std::move(fallback);
    }

    // This conversion is not explicit, so `std::optional<T> kept = view;`
    // compiles. It makes a copy, which is safe to keep.

    /// A copy, so that a getter's result can be given to a setter.
    operator std::optional<T>() const
    {
        return m_value ? std::optional<T>{*m_value} : std::nullopt;
    }

    // C++ note: friend functions. These operators are written inside the class
    // but are not members. friend lets a function outside the class read the
    // private members. The compiler looks at them only when one side of the ==
    // is an OptRef, so they do not get in the way of other types. Since C++20
    // the compiler also derives != and the swapped order, `five == view`.
    //
    // As with std::optional, two absent values are equal, and an absent value
    // is not equal to a present one, even if that has the default value.

    friend bool operator==(const OptRef &a, const OptRef &b)
    {
        return a.m_value && b.m_value ? *a.m_value == *b.m_value : a.m_value == b.m_value;
    }

    friend bool operator==(const OptRef &a, const std::optional<T> &b)
    {
        return a.m_value && b ? *a.m_value == *b : a.has_value() == b.has_value();
    }

    friend bool operator==(const OptRef &a, const T &b)
    {
        return a.m_value && *a.m_value == b;
    }

    friend bool operator==(const OptRef &a, std::nullopt_t) noexcept
    {
        return !a.m_value;
    }

  private:
    // C++ note: friend classes. This lets PackAccess (Pack.h), and no other
    // class, use the private members. The constructor below takes any pointer
    // and cannot check it. It is correct only for a pointer to a live value that
    // stays alive as long as the view is used. Keeping it private means that only
    // the code that stores the values has to get this right.
    friend struct PackAccess;

    /// A view of `*value`. `value` must not be nullptr.
    explicit OptRef(const T *value) noexcept : m_value{value}
    {
    }

    // C++ note: a static variable inside a function is created the first time
    // the function runs and exists until the program ends, so a reference to it
    // can be returned. It is created only once, even when two threads call the
    // function at the same time, like LazyLock in Rust. There is one for each
    // T.
    static const T &defaultValue() noexcept
    {
        static const T value{};
        return value;
    }

    const T *m_value{nullptr};
};

} // namespace mx::core
