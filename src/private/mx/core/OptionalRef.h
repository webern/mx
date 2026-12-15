// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <optional>
#include <utility>

namespace mx::core
{

/// A view of an attribute that may be absent. It reads like std::optional,
/// and every access is defined: an absent attribute reads as T's
/// default-constructed value, so nothing here throws.
///
/// The view borrows from the element it came from. Calling any setter on that
/// element, or destroying it, ends the view, because setting one attribute
/// can move the others. To keep a value longer, copy it or assign the view to
/// a std::optional.
template <typename T> class OptionalRef final
{
  public:
    using value_type = T;

    /// An absent attribute.
    OptionalRef() noexcept = default;

    /// A view of `value`, or an absent attribute when it is nullptr.
    explicit OptionalRef(const T *value) noexcept : m_value{value}
    {
    }

    bool has_value() const noexcept
    {
        return m_value != nullptr;
    }

    explicit operator bool() const noexcept
    {
        return m_value != nullptr;
    }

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

    T value_or(T fallback) const
    {
        return m_value ? *m_value : std::move(fallback);
    }

    /// A copy, so that a getter's result can be given to a setter.
    operator std::optional<T>() const
    {
        return m_value ? std::optional<T>{*m_value} : std::nullopt;
    }

    friend bool operator==(const OptionalRef &a, const OptionalRef &b)
    {
        return a.m_value && b.m_value ? *a.m_value == *b.m_value : a.m_value == b.m_value;
    }

    friend bool operator==(const OptionalRef &a, const std::optional<T> &b)
    {
        return a == OptionalRef{b ? &*b : nullptr};
    }

    friend bool operator==(const OptionalRef &a, const T &b)
    {
        return a.m_value && *a.m_value == b;
    }

    friend bool operator==(const OptionalRef &a, std::nullopt_t) noexcept
    {
        return !a.m_value;
    }

  private:
    static const T &defaultValue() noexcept
    {
        static const T value{};
        return value;
    }

    const T *m_value{nullptr};
};

} // namespace mx::core
