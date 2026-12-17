// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

#pragma once

#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace mx::core
{

/// An optional value kept on the heap. It reads like std::optional, but an
/// absent value costs one pointer instead of the full size of T.
///
/// The generator uses it for optional child elements, groups and choices.
/// Most of these are absent in real files, and storing them inline made
/// every note, direction and barline as large as all of its rare children
/// put together.
///
/// It behaves as a value: copies are deep, and == compares the values.
template <typename T> class BoxedOptional
{
  public:
    using value_type = T;

    BoxedOptional() noexcept = default;

    BoxedOptional(std::nullopt_t) noexcept
    {
    }

    BoxedOptional(T value) : m_value{std::make_unique<T>(std::move(value))}
    {
    }

    BoxedOptional(std::optional<T> &&value)
    {
        if (value)
        {
            m_value = std::make_unique<T>(std::move(*value));
        }
    }

    /// Anything that converts to T, as std::optional<T> accepts it.
    template <typename U>
        requires(!std::is_same_v<std::remove_cvref_t<U>, T> && !std::is_same_v<std::remove_cvref_t<U>, BoxedOptional> &&
                 !std::is_same_v<std::remove_cvref_t<U>, std::optional<T>> &&
                 !std::is_same_v<std::remove_cvref_t<U>, std::nullopt_t> && std::is_constructible_v<T, U &&> &&
                 std::is_convertible_v<U &&, T>)
    BoxedOptional(U &&value) : m_value{std::make_unique<T>(std::forward<U>(value))}
    {
    }

    BoxedOptional(const BoxedOptional &other) : m_value{other.m_value ? std::make_unique<T>(*other.m_value) : nullptr}
    {
    }

    BoxedOptional(BoxedOptional &&) noexcept = default;

    BoxedOptional &operator=(const BoxedOptional &other)
    {
        if (this != &other)
        {
            m_value = other.m_value ? std::make_unique<T>(*other.m_value) : nullptr;
        }
        return *this;
    }

    BoxedOptional &operator=(BoxedOptional &&) noexcept = default;

    BoxedOptional &operator=(std::nullopt_t) noexcept
    {
        m_value.reset();
        return *this;
    }

    ~BoxedOptional() = default;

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
        return *m_value;
    }

    T &operator*() noexcept
    {
        return *m_value;
    }

    const T *operator->() const noexcept
    {
        return m_value.get();
    }

    T *operator->() noexcept
    {
        return m_value.get();
    }

    /// Throws std::bad_optional_access when empty, as std::optional does.
    const T &value() const
    {
        if (!m_value)
        {
            throw std::bad_optional_access{};
        }
        return *m_value;
    }

    T &value()
    {
        if (!m_value)
        {
            throw std::bad_optional_access{};
        }
        return *m_value;
    }

    template <typename U> T value_or(U &&fallback) const
    {
        return m_value ? *m_value : static_cast<T>(std::forward<U>(fallback));
    }

    template <typename... Args> T &emplace(Args &&...args)
    {
        m_value = std::make_unique<T>(std::forward<Args>(args)...);
        return *m_value;
    }

    void reset() noexcept
    {
        m_value.reset();
    }

    /// A std::optional copy of the value, for code that needs one.
    std::optional<T> toOptional() const
    {
        return m_value ? std::optional<T>{*m_value} : std::nullopt;
    }

    friend bool operator==(const BoxedOptional &a, const BoxedOptional &b)
    {
        if (!a.m_value || !b.m_value)
        {
            return !a.m_value && !b.m_value;
        }
        return *a.m_value == *b.m_value;
    }

    friend bool operator==(const BoxedOptional &a, std::nullopt_t) noexcept
    {
        return !a.m_value;
    }

  private:
    std::unique_ptr<T> m_value;
};

} // namespace mx::core
