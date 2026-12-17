// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// mx's own XML reader. It does not need an XML library, so it is compiled
// whichever XML backend a build uses.

#pragma once

#include "mx/xml/Concept.h"
#include "mx/xml/text/TextInput.h"

#include <cstddef>
#include <forward_list>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mx::xml
{

/// Satisfies XmlReader, which documents the order the calls have to come in and
/// what each of them does.
///
/// The reader keeps the whole text in memory, as UTF-8, and a position in it.
/// Each call moves the position just far enough to give its answer. There is no
/// tree. Names, attribute values and texts are views of the text in memory.
///
/// Decoding in place. A value can be written differently from what it means:
/// `&amp;` in the text means `&`. The reader decodes an attribute value or a
/// text by writing over it. That works because decoding never makes it longer.
/// But it means that the reader must not go over a value again once it is
/// decoded, since a decoded `&lt;` looks like the start of a tag. And nothing
/// around the value may change, because it has not been read yet or because a
/// view of it was given out.
///
/// The zero at the end. After the text there is one more byte, which is zero. A
/// zero is not a part of a name, a space or anything else that the reader goes
/// over, so each loop over the text stops there by itself. Nothing is compared
/// with the size of the text. The rule that this needs is to look at a byte only
/// after finding that the byte before it is not zero. When the text has a zero
/// byte in the middle, the document ends there, as it does for pugixml.
///
/// Calls that come out of order do not do any harm. The reader ignores them, and
/// what they return is empty:
///
/// - every call before the reader is opened, except for the `open` functions
/// - `descend`, `next`, `attributes` and `text` when the reader is at the end
/// - `ascend` when it is not at the end
///
/// After `ascend` the element looks like one without attributes and content.
/// Opening a reader again starts over with the new document, and makes every
/// string_view from before invalid.
///
/// Given the same bytes, the reader finds the same document as mx's copy of
/// pugixml, or the same error. XmlReaderParityTest.cpp compares the two. When mx
/// gets a newer pugixml that reads something differently, that test fails, and
/// the reader has to change in the same way.
///
/// There is one exception, for a document that declares Latin-1 but has only
/// ASCII in it. When pugixml opens a file or a stream, it treats the last byte of
/// such a document in a special way, and not when it is given a string. If the
/// document is cut off, or has a zero byte near its end, the error or its offset
/// can be different, and it can even be that only one of the two is an error.
/// TextReader does what pugixml does with a string in all three cases. TreeReader
/// opens files and streams with pugixml, so the two readers can differ there.
class TextReader
{
  public:
    TextReader() = default;
    TextReader(const TextReader &) = delete;
    TextReader &operator=(const TextReader &) = delete;

    ParseResult openFile(const char *path);
    ParseResult openString(std::string_view text);
    ParseResult openStream(std::istream &in);

    bool atElement() const
    {
        return m_position != Position::end;
    }

    std::string_view name() const
    {
        return m_name;
    }

    std::span<const AttributeView> attributes()
    {
        return m_attributes;
    }

    std::string_view text();
    void descend();
    void next();
    void ascend();

    const ParseResult &error() const
    {
        return m_result;
    }

  private:
    enum class Position
    {
        // On an element whose start tag has been read. m_next is in its content.
        beforeContent,

        // On an element of which nothing is left to read: <a/>, or an element
        // that ascend() came back to. m_next is after it.
        afterElement,

        // At the end of the children of the innermost open element, or of the
        // document. m_next is after the end tag. Also before the reader is
        // opened, and for good after an error.
        end,
    };

    // What to do with a start tag.
    enum class Mode
    {
        // Make its element the current one, and decode the attributes.
        read,

        // Only check the syntax. Finds the same errors as reading it does.
        skip,
    };

    ParseResult start(ParseStatus status);
    void goToEnd();
    void goToNextTag();
    bool skipElements(std::size_t depth);

    // These go over one piece of the document. They take the position of its
    // first character and return the position after its last one. When the
    // piece is malformed they record the error and return nullptr.
    char *skipToTag(char *s);
    char *skipAfterExclamationMark(char *s);
    char *skipDoctype(char *s);
    char *skipDoctypeQuoteOrComment(char *s);
    char *skipDoctypeSection(char *s);
    char *skipInstruction(char *s);
    template <Mode mode> char *readStartTag(char *s);
    template <Mode mode> char *readAttributes(char *s);
    char *readEndTag(char *s);

    char *findCdataContent(char *s);
    char *afterText(char *s) const;
    char *fail(const char *description, const char *where);

    TextInput m_input;

    // What has not been read yet begins here. Does not mean anything before the
    // reader is opened and after an error.
    char *m_next = nullptr;

    Position m_position = Position::end;

    // The names of the elements whose end tag is still to come, outermost
    // first. The end tag has to have the same name. Also has the element that
    // descend() went into after its end, until ascend() leaves it.
    std::vector<std::string_view> m_openElements;

    // About the current element. Empty at the end.
    std::string_view m_name;
    std::vector<AttributeView> m_attributes;
    std::string_view m_text;

    // True when m_text has been looked for, and found or not.
    bool m_isTextKnown = false;

    // Texts that are not in m_input. See text().
    std::forward_list<std::string> m_copiedTexts;

    ParseResult m_result;
};

static_assert(XmlReader<TextReader>);

} // namespace mx::xml
