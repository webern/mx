// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <memory>
#include <utility>

namespace mx::core
{

/// A value kept on the heap that is always present. It behaves as a value:
/// copies are deep, and == compares the values.
///
/// Some generated choices store their alternatives in a Box. A
/// std::variant is as large as its largest alternative, so a choice
/// between a staccato and a tuplet would otherwise cost as much as a
/// tuplet every time. In a Box each alternative costs one pointer plus
/// its own size.
template <typename T> class Box
{
  public:
    Box() : m_value{std::make_unique<T>()}
    {
    }

    Box(T value) : m_value{std::make_unique<T>(std::move(value))}
    {
    }

    Box(const Box &other) : m_value{other.m_value ? std::make_unique<T>(*other.m_value) : nullptr}
    {
    }

    Box(Box &&) noexcept = default;

    Box &operator=(const Box &other)
    {
        if (this != &other)
        {
            m_value = other.m_value ? std::make_unique<T>(*other.m_value) : nullptr;
        }
        return *this;
    }

    Box &operator=(Box &&) noexcept = default;

    ~Box() = default;

    /// Precondition: the Box was not moved from.
    const T &get() const noexcept
    {
        return *m_value;
    }

    friend bool operator==(const Box &a, const Box &b)
    {
        if (!a.m_value || !b.m_value)
        {
            return !a.m_value && !b.m_value;
        }
        return *a.m_value == *b.m_value;
    }

  private:
    // Null only after a move.
    std::unique_ptr<T> m_value;
};

/// The stored alternative of a choice, whether or not it is boxed.
template <typename T> const T &unbox(const Box<T> &value) noexcept
{
    return value.get();
}

template <typename T> const T &unbox(const T &value) noexcept
{
    return value;
}

} // namespace mx::core
