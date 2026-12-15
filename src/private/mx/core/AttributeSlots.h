// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Hand-written runtime for the generated mx::core model; never regenerated.

// Reading order
// -------------
// Four files explain how the attributes of an element are packed into little
// memory. They are written to be read in this order:
//
//   1. AttributeSlots.h    the storage: what is kept, and where  (you are here)
//   2. AttributeSlots.cpp  adding, removing, copying and moving values
//   3. OptRef.h            the view of a value that a getter returns
//   4. AttributeSet.h      the typed layer that the element classes use
//
// Then generated/Stem.h and generated/Stem.cpp show an element that uses it.
//
// The comments in these files say more than is usual here. They are meant for
// a programmer who does not write much C++. Each C++ idea is explained in a
// "C++ note" the first time it comes up in the reading order. Skip the notes
// if you know C++ well.
//
// The idea
// --------
// MusicXML allows many optional attributes on most elements, and real files
// use few of them. A std::optional member for each one would reserve room for
// every value, present or not. Here an element keeps a 32-bit mask that says
// which attributes are present, and one 16-byte slot for each of those.
//
// For example, <stem> has five optional attributes: default-x, default-y,
// relative-x, relative-y and color, numbered from 0 to 4. This is what is
// stored for <stem default-x="10" color="#FF0000">:
//
//   mask     1 0001       bits 0 and 4 are set
//   slot 0   default-x    no bits are set below bit 0
//   slot 1   color        one bit is set below bit 4
//
// To find the slot of an attribute, count the bits that are set below its bit.

// C++ note: headers. #include pastes the text of a header into the file that
// asks for it, and every .cpp file is compiled separately. #pragma once makes
// the compiler skip the second paste when a header is reached twice. It is not
// in the C++ standard, but every major compiler has it.
#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

namespace mx::core
{

// C++ note: inline constexpr. constexpr makes this a constant that the
// compiler knows while it compiles, so it can be an array length. inline lets
// the same definition appear in every .cpp file that includes this header and
// makes them all share one constant. Without it, each file would get a private
// copy. For most other things, such as functions, a second definition without
// inline is an error.
//
// C++ note: integer types. The size of int and long depends on the platform.
// std::uint32_t is always 32 bits, and unsigned. Unsigned is the safe choice
// for bit masks: no bit means "negative", and overflow wraps around. Overflow
// of a signed integer is undefined behavior.
//
// C++ note: undefined behavior, or UB. The standard says nothing about what a
// program does after UB. The compiler assumes that UB never happens and
// optimizes on that assumption, so a mistake may seem to work and then fail
// with another compiler or setting. Think of all C++ code as being inside
// Rust's "unsafe": following the rules is up to the programmer. Many of the
// notes below are about such rules.

/// How many attribute values an element holds inside itself before it moves
/// them to the heap. Nearly every element in real files has two optional
/// attributes or fewer.
inline constexpr std::uint32_t kAttributeInlineSlots = 2;

// C++ note: storage and objects. C++ keeps these apart. Storage is only
// memory. An object, such as a Decimal, exists in that memory from the time it
// is constructed until it is destroyed, which is called its lifetime. Using a
// Decimal where none was constructed is UB, even if the bytes look right.
//
// C++ note: std::byte is the type for plain memory. It is not a character or a
// number. C++ allows an object of another type to be constructed inside an
// array of std::byte, and that is what a slot is for. Rust's closest type is
// MaybeUninit.
//
// C++ note: alignas. A type has an alignment: its address must be a multiple
// of it. On 64-bit platforms that is 8 for a double and for a pointer. An
// array of bytes could start at any address, so alignas(8) asks for one that
// is a multiple of 8. Using a misaligned object is UB, and some processors
// stop the program.

/// Holds the value of one attribute that is present, or a pointer to the
/// value when the value does not belong in a slot (see kAttributeInPlace).
struct AttributeSlot
{
    alignas(8) std::byte bytes[16];
};

// C++ note: static_assert is checked while compiling. If it is false, the
// program does not compile. It is not part of the running program. Use it to
// write down what the code relies on, so that a change of type or platform
// that breaks it is found at once. sizeof and alignof give the size and the
// alignment of a type in bytes.
static_assert(sizeof(AttributeSlot) == 16 && alignof(AttributeSlot) == 8);
static_assert(sizeof(void *) <= sizeof(AttributeSlot));

// C++ note: moving. In Rust a move copies the bytes of a value, and the
// compiler forgets the original. This works for every type. In C++ a type can
// have a move constructor, a function that builds the new object from the old
// one. The old object still exists afterwards, and is still destroyed later.
// So C++ code must not assume that copying the bytes of an object moves it.
//
// An example of why: a std::string in libstdc++, GCC's library, keeps short
// text inside itself and holds a pointer to that text. After a copy of the
// bytes, the pointer in the new string would still point into the old one.
//
// C++ note: trivially copyable. For some types, such as integers, enums,
// pointers and structs made of them, the standard does promise that copying
// the bytes copies the value. std::is_trivially_copyable_v<T> is true for
// those. It is a type trait: a question about a type that the compiler answers
// while it compiles.
//
// C++ note: variable templates and specialization. The line below is a
// template: it defines one constant for each type T that it is used with. The
// part after the = is the general answer. A type can replace it with another
// answer, called a specialization. Decimal.h has one:
//
//   template <> inline constexpr bool kAttributeRelocatable<Decimal> = true;
//
// This is like an unsafe marker trait in Rust. The compiler cannot check the
// claim. A specialization belongs right below its type, as in Decimal.h. If
// some code used the constant before it saw the specialization, the program
// would be invalid, and the compiler is not required to say so.
//
// C++ note: where this goes beyond the standard. Decimal has a destructor and
// is not trivially copyable, so C++20 does not promise that copying its bytes
// moves it. By the letter of the standard, no Decimal was constructed at the
// new address. In practice the major compilers do what one expects, and widely
// used libraries such as Qt and Folly move objects this way. It is safe here
// because a Decimal holds a number and at most a pointer to text on the heap.
// Neither depends on the address of the Decimal. Only
// AttributeSlots::takeFrom relies on this.

/// True when a T can be moved to another address by copying its bytes and
/// forgetting the original. Every trivially copyable type can. Another type
/// says so by specializing this, which is only right when the type does not
/// hold a pointer into itself. std::string must never be specialized: in
/// libstdc++ it points into itself.
///
/// A type that could be relocated but does not say so is kept on the heap,
/// which costs memory and is still correct.
template <typename T> inline constexpr bool kAttributeRelocatable = std::is_trivially_copyable_v<T>;

/// True when a T is stored directly in its slot. Otherwise the slot holds a
/// pointer to a T on the heap. All three conditions must be true:
///
/// - sizeof: the T must fit in the 16 bytes of a slot. A larger one would
///   write over the next slot. A std::string is 24 or 32 bytes on common
///   64-bit platforms, so it fails here already. On some 32-bit platforms it
///   is small enough, and then the third condition keeps it out.
/// - alignof: the address of a slot is a multiple of 8, and nothing more is
///   promised. A T that needs a multiple of 16 could end up misaligned.
/// - kAttributeRelocatable: when an element is moved, its inline slots are
///   moved by copying their bytes (see AttributeSlots::takeFrom). That code
///   does not know the types of the values, so all of them must allow it.
///
/// A pointer always passes these conditions, which is why a slot can hold a
/// pointer to any other T.
///
/// The compiler works this out separately for each T, while it compiles, for
/// the platform it compiles for. Code that tests it with `if constexpr` (see
/// AttributeSet.h) is compiled for one of the two cases, and there is no test
/// left when the program runs. The answer can differ between platforms,
/// because sizes do. Both ways of storing a value are correct. They differ in
/// memory use.
template <typename T>
inline constexpr bool kAttributeInPlace =
    sizeof(T) <= sizeof(AttributeSlot) && alignof(T) <= alignof(AttributeSlot) && kAttributeRelocatable<T>;

// C++ note: enum class is an enumeration whose names stay inside the type
// (AttributeSlotOp::copy), and which does not turn into an integer by itself.
// The type after the colon is the integer that stores it. Unlike a Rust enum,
// its cases cannot hold data, and a switch is not required to cover them all.

/// The operations that need to know the type of the value in a slot.
enum class AttributeSlotOp : std::uint8_t
{
    copy,
    move,
    destroy,
    equal
};

// C++ note: function pointers. The last line below names a type: a pointer to
// a function with these parameters that returns bool. Rust would write it as
// fn(...) -> bool. The storage code receives such a function and calls it when
// it has to know the type of a value. This is called type erasure: the storage
// is compiled once, and only the small function differs between elements. The
// usual C++ tool for this is a virtual function, but that adds a hidden
// pointer to every object, and these objects are meant to be small.
//
// C++ note: exceptions. An error in C++ is often reported by throwing an
// exception. It leaves each function in turn, destroying local variables on
// the way, until a catch block takes it. Any function that allocates memory
// can throw std::bad_alloc. So "may throw" below means that the code has to be
// in a good state at that point.

/// Performs `op` for the attribute numbered `bit`.
///
/// - copy and move construct the value in `to` from `from`. move also
///   destroys `from`.
/// - destroy destroys `to` and ignores `from`.
/// - equal compares the two values and returns the result. The other
///   operations return true.
///
/// Only copy may throw. copy and equal do not change `from`.
using AttributeSlotOps = bool (*)(AttributeSlotOp op, std::uint32_t bit, AttributeSlot *to, AttributeSlot *from);

/// The storage behind AttributeSet. It keeps one slot for each attribute that
/// is present and knows nothing about the types of the values, so all element
/// classes share this code.
///
/// Attributes are numbered from 0 to 31. Bit n of the mask is set when
/// attribute n is present. The slots are in order of attribute number, so the
/// slot of an attribute is found by counting the set bits below its own. The
/// slots are inside the object while there are at most kAttributeInlineSlots
/// of them, and all on the heap when there are more.
///
/// The destructor does not destroy the values, because that takes the
/// operations function. The owner calls clear first.
class AttributeSlots final
{
  public:
    // C++ note: constructors and noexcept. A function with the name of the
    // class is a constructor. It runs when an object is created. noexcept is a
    // promise that a function does not throw. If it throws anyway, the program
    // ends. Other code can ask about the promise: a std::vector that grows
    // moves its elements if their move constructor is noexcept, and otherwise
    // copies them if it can. So noexcept can make a large difference in speed.

    // Not defaulted: the inline slots start uninitialized, and a defaulted
    // constructor would not let a const element be declared without braces.
    AttributeSlots() noexcept
    {
    }

    // C++ note: deleted functions. C++ writes a copy constructor and a copy
    // assignment for a class by itself, and they copy each member. Here that
    // would copy the pointer to the heap, and two objects would both free the
    // same memory. "= delete" removes them, so a copy by mistake does not
    // compile. It also keeps the compiler from writing the move versions.
    // Rust has the opposite default: a type cannot be copied until it says so.
    AttributeSlots(const AttributeSlots &) = delete;
    AttributeSlots &operator=(const AttributeSlots &) = delete;

    // C++ note: shifting. std::uint32_t{1} << bit is a number with only that
    // bit set. A plain 1 is a signed int, where bit 31 is the sign, so the 1
    // is given an unsigned type. Shifting a 32-bit number by 32 or more is UB.
    // This is why an attribute number must be 31 or less. The code generator
    // rejects an element class with more than 32 optional attributes.
    //
    // C++ note: const after the parameter list means that the function does
    // not change the object, like &self in Rust. A function without it is like
    // &mut self.
    bool has(std::uint32_t bit) const noexcept
    {
        return (m_mask & (std::uint32_t{1} << bit)) != 0;
    }

    // C++ note: overloading. There are two functions named find, and the
    // compiler picks one by whether the object is const. A const object gives
    // a pointer through which the slot cannot be changed.

    /// The slot of the attribute, or nullptr when it is absent.
    const AttributeSlot *find(std::uint32_t bit) const noexcept
    {
        return has(bit) ? slots() + indexOf(bit) : nullptr;
    }

    AttributeSlot *find(std::uint32_t bit) noexcept
    {
        return has(bit) ? slots() + indexOf(bit) : nullptr;
    }

    /// Makes room for an attribute that is absent and returns its slot. The
    /// slot is uninitialized: the caller constructs the value in it, and that
    /// must not throw.
    AttributeSlot *insert(std::uint32_t bit, AttributeSlotOps ops);

    /// Removes the attribute, if it is present.
    void erase(std::uint32_t bit, AttributeSlotOps ops) noexcept;

    /// Removes every attribute.
    void clear(AttributeSlotOps ops) noexcept;

    // C++ note: references. `const AttributeSlots &` is a reference. It is
    // like a pointer that is never null and always refers to the same object,
    // and it is used without * or ->. Nothing checks how long the object
    // lives, so a reference can be left dangling.

    /// Copies the values of `other`. This object must be empty, and is still
    /// empty if a copy throws.
    void copyFrom(const AttributeSlots &other, AttributeSlotOps ops);

    /// Takes the values of `other` and leaves it empty. This object must be
    /// empty.
    void takeFrom(AttributeSlots &other) noexcept;

    /// True when both have the same attributes with equal values.
    bool equals(const AttributeSlots &other, AttributeSlotOps ops) const noexcept;

  private:
    // C++ note: std::popcount counts the bits that are set, like count_ones in
    // Rust. Many processors do it in one instruction. It returns a signed int,
    // and static_cast writes the conversion out, so that a reader can see it
    // and the compiler does not warn about it.
    std::uint32_t count() const noexcept
    {
        return static_cast<std::uint32_t>(std::popcount(m_mask));
    }

    // Subtracting 1 from a number with one bit set gives a number with all the
    // bits below it set. For bit 4: 1 0000 becomes 0 1111. The & then keeps
    // only the attributes that come before this one.
    std::uint32_t indexOf(std::uint32_t bit) const noexcept
    {
        return static_cast<std::uint32_t>(std::popcount(m_mask & ((std::uint32_t{1} << bit) - std::uint32_t{1})));
    }

    bool onHeap() const noexcept
    {
        return count() > kAttributeInlineSlots;
    }

    const AttributeSlot *slots() const noexcept
    {
        return onHeap() ? m_heap : m_inline;
    }

    AttributeSlot *slots() noexcept
    {
        return onHeap() ? m_heap : m_inline;
    }

    // C++ note: placement new. `new T` allocates memory and constructs a T in
    // it. `::new (address) T` only constructs, in memory that is already
    // there. The leading :: and the cast to void * make sure that it is the
    // standard version, even if a class defines its own `new`.
    //
    // Here it constructs the array of inline slots, because that array is a
    // union member whose lifetime has not started (see the union below). The
    // bytes are left as they are, so this does not cost any instructions.
    // Writing () or {} at the end would fill them with zeros, which takes time.

    /// Starts the use of the inline slots and returns them. This object must
    /// be empty, or have its slots on the heap.
    AttributeSlot *startInline() noexcept
    {
        return ::new (static_cast<void *>(m_inline)) AttributeSlot[kAttributeInlineSlots];
    }

    std::uint32_t m_mask{0};

    // C++ note: unions. The members of a union share the same memory, so it is
    // as large as its largest member. Only one member is alive at a time, and
    // reading another one is UB. The union does not know which one it is. Here
    // the mask tells: with more slots than fit inside the object it is m_heap,
    // and otherwise m_inline. A Rust enum keeps track of this by itself.
    // This union is unnamed, so its members are used as if they were members of
    // the class.
    union {
        AttributeSlot m_inline[kAttributeInlineSlots];
        // At least as long as the slot count.
        AttributeSlot *m_heap;
    };
};

// The mask takes 4 bytes. 4 unused bytes follow it, because the slots must
// start at a multiple of 8.
static_assert(sizeof(AttributeSlots) == 8 + 16 * kAttributeInlineSlots && alignof(AttributeSlots) == 8);

} // namespace mx::core
