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
// A getter such as Stem::defaultX cannot return a reference to a std::optional
// member, because an element does not have one. It could return a new
// std::optional, but that would copy the value, and some values hold text. So
// it returns an OptRef, which is a pointer to the value in its slot, or null
// when the attribute is absent. Rust would write Option<&T>.

#pragma once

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
// C++ note: macros. #define gives a name to a piece of text, which replaces
// the name before the code is compiled. GCC and MSVC do not know this
// attribute and could warn about it, so for them the text is empty.

// Marks a member function whose result refers to the object it was called on.
#if defined(__clang__) && __has_cpp_attribute(clang::lifetimebound)
#define MX_LIFETIMEBOUND [[clang::lifetimebound]]
#else
#define MX_LIFETIMEBOUND
#endif

namespace mx::core
{

// C++ note: class templates. OptRef<T> is like a generic struct in Rust: the
// compiler makes a separate class for each T. Unlike Rust, there are no trait
// bounds here. The compiler only finds out that a T does not fit when it
// compiles a function that uses it.

/// A view of an attribute that may be absent. It reads like std::optional,
/// and every access is defined: an absent attribute reads as T's
/// default-constructed value, so nothing here throws.
///
/// The view borrows from the element it came from. Calling any setter on that
/// element, or destroying it, ends the view, because setting one attribute
/// can move the others. To keep a value longer, copy it or assign the view to
/// a std::optional. Only an AttributeSet can make a view of a value.
template <typename T> class OptRef final
{
  public:
    // The name that std::optional uses for T. Code that works with both can
    // ask either one for its type.
    using value_type = T;

    // C++ note: "= default" asks the compiler to write the function. This one
    // gives each member the value next to its declaration, so m_value is null.

    /// An absent attribute.
    OptRef() noexcept = default;

    bool has_value() const noexcept
    {
        return m_value != nullptr;
    }

    // C++ note: conversion operators and explicit. `operator bool` lets an
    // object be used as a bool. explicit limits that to places that ask for a
    // bool, such as `if (view)`. Without explicit, C++ would also convert it
    // by itself elsewhere, and a mistake such as `int n = view;` would compile
    // and give 0 or 1.
    explicit operator bool() const noexcept
    {
        return m_value != nullptr;
    }

    // C++ note: a class can define what * and -> mean, like Deref in Rust. For
    // `view->name` the compiler calls operator-> and uses the pointer that it
    // returns. Following a null pointer is UB, so neither operator does that:
    // both go through value(), which always has something to refer to.
    // std::optional does not have this check, and * on an empty one is UB.

    const T &operator*() const noexcept
    {
        return value();
    }

    /// Never null.
    const T *operator->() const noexcept
    {
        return &value();
    }

    /// The value, or T's default value when the attribute is absent.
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
    // C++ note: friend classes. This lets AttributeSet, and no other class,
    // use the private members. The constructor below takes any pointer and
    // cannot check it. It is correct only for a pointer to a live value that
    // stays alive as long as the view is used. Keeping it private means that
    // one function, AttributeSet::get, has to get this right.
    template <typename Attr, auto Ops> friend class AttributeSet;

    // C++ note: the part after the colon sets the members before the body
    // runs. explicit here keeps a plain pointer from turning into a view by
    // itself.

    /// A view of `value`, which must not be nullptr.
    explicit OptRef(const T *value) noexcept : m_value{value}
    {
    }

    // C++ note: static inside a function. This variable is created the first
    // time the function runs and then exists until the program ends, so a
    // reference to it can be returned. A reference to an ordinary local
    // variable would dangle. C++ makes sure that it is created only once, even
    // when two threads call the function at the same time. Rust has LazyLock
    // for this. There is one such value for each T, and it is never changed.
    static const T &defaultValue() noexcept
    {
        static const T value{};
        return value;
    }

    const T *m_value{nullptr};
};

} // namespace mx::core
