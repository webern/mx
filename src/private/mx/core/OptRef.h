// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Reading order
// -------------
//   1. AttributeSlots.h    the storage: what is kept, and where
//   2. AttributeSlots.cpp  adding, removing, copying and moving values
//   3. OptRef.h            the view of a value that a getter returns
//                          (you are here)
//   4. AttributeSet.h      the typed layer that the element classes use
//
// AttributeSlots.h explains the layout and how to read the C++ notes.
//
// The getter of every optional attribute and child element returns an OptRef.
// The value may be in a slot of an AttributeSet, in a std::optional member, or
// on the heap behind a BoxedOptional, so a getter cannot always return a
// reference to a std::optional. It could return a new std::optional, but that
// would copy the value, and some values are whole elements. So it returns an
// OptRef, which is a pointer to the value wherever it is, or null when the
// value is absent. Rust would write Option<&T>.

#pragma once

#include "mx/core/BoxedOptional.h"

#include <optional>
#include <utility>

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
// that calling a setter ends a view, or that a reference taken from value()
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
/// The view borrows from the element it came from. Calling any setter on that
/// element, or destroying it, ends the view, because setting one attribute
/// can move the others. To keep a value longer, copy it or assign the view to
/// a std::optional.
template <typename T> class OptRef final
{
  public:
    // The name that std::optional uses for T. Code that works with both can
    // ask either one for its type.
    using value_type = T;

    /// An absent value.
    OptRef() noexcept = default;

    // These are named functions and not constructors. With a constructor,
    // passing a std::optional where an OptRef is expected could make a view
    // without anyone noticing.

    /// A view of the value in `member`, which must outlive the view.
    static OptRef of(const std::optional<T> &member MX_LIFETIMEBOUND) noexcept
    {
        return member ? OptRef{&*member} : OptRef{};
    }

    /// A view of the value in `member`, which must outlive the view.
    static OptRef of(const BoxedOptional<T> &member MX_LIFETIMEBOUND) noexcept
    {
        return member ? OptRef{&*member} : OptRef{};
    }

    // C++ note: = delete makes a call that picks this function an error. The
    // compiler picks these two for a temporary, such as the result of a
    // function. It is gone at the end of the statement, so a view of it would
    // dangle.
    static OptRef of(const std::optional<T> &&) = delete;
    static OptRef of(const BoxedOptional<T> &&) = delete;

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
    // C++ note: friend classes. This lets AttributeSet and PackAccess (Pack.h),
    // and no other class, use the private members. The constructor below takes
    // any pointer and cannot check it. It is correct only for a pointer to a
    // live value that stays alive as long as the view is used. Keeping it
    // private means that only the code that stores the values, and the functions
    // named `of`, have to get this right.
    template <typename Attr, auto Ops> friend class AttributeSet;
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
