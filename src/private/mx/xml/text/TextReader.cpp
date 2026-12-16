// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

// Adapted from pugixml 1.16, which has this license:
//
// Copyright (c) 2006-2026 Arseny Kapoulkine
//
// Permission is hereby granted, free of charge, to any person
// obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without
// restriction, including without limitation the rights to use,
// copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following
// conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
// OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
// HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
// WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
// OTHER DEALINGS IN THE SOFTWARE.

#include "mx/xml/text/TextReader.h"

#include "mx/xml/text/Utf8.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

namespace mx::xml
{

// Why a document is malformed, in pugixml's words.
constexpr const char *kTextReaderBadInstruction = "Error parsing document declaration/processing instruction";
constexpr const char *kTextReaderBadComment = "Error parsing comment";
constexpr const char *kTextReaderBadCdata = "Error parsing CDATA section";
constexpr const char *kTextReaderBadDoctype = "Error parsing document type declaration";
constexpr const char *kTextReaderBadStartTag = "Error parsing start element tag";
constexpr const char *kTextReaderBadAttribute = "Error parsing element attribute";
constexpr const char *kTextReaderMismatch = "Start-end tags mismatch";

// The groups of characters that the reader looks for. Each is one bit, so that
// a number can hold all the groups that a character is in.
constexpr unsigned char kTextReaderSpace = 1 << 0;
constexpr unsigned char kTextReaderNameStart = 1 << 1;
constexpr unsigned char kTextReaderName = 1 << 2;
// The characters at which decoding has something to do, or is finished.
constexpr unsigned char kTextReaderStopsText = 1 << 3;
constexpr unsigned char kTextReaderStopsAttribute = 1 << 4;
constexpr unsigned char kTextReaderStopsCdata = 1 << 5;

using TextReaderGroups = std::array<unsigned char, 256>;

// Finds the groups of every value that a byte can have.
constexpr TextReaderGroups textReaderGroups()
{
    TextReaderGroups groups{};
    const auto add = [&groups](std::string_view characters, unsigned char group) {
        for (const char c : characters)
        {
            groups[static_cast<unsigned char>(c)] |= group;
        }
    };
    add(" \t\n\r", kTextReaderSpace);

    // In UTF-8 the characters that are not ASCII consist of bytes of 0x80 and
    // above. All of them are accepted in a name, although XML does not allow
    // every one.
    constexpr unsigned char anywhere = kTextReaderNameStart | kTextReaderName;
    add("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_:", anywhere);
    for (std::size_t byte = 0x80; byte < groups.size(); ++byte)
    {
        groups[byte] |= anywhere;
    }
    add("0123456789-.", kTextReaderName);

    // The zero at the end of the text stops everything.
    constexpr std::string_view zero{"\0", 1};
    add(zero, kTextReaderStopsText | kTextReaderStopsAttribute | kTextReaderStopsCdata);
    add("<&\r", kTextReaderStopsText);
    add("\"'&\r\n\t", kTextReaderStopsAttribute);
    add("]\r", kTextReaderStopsCdata);
    return groups;
}

constexpr TextReaderGroups kTextReaderGroups = textReaderGroups();

inline bool textReaderIs(char c, unsigned char group)
{
    return (kTextReaderGroups[static_cast<unsigned char>(c)] & group) != 0;
}

// Returns the first position from `s` on whose character is not in the group.
// Stops at the zero, so the group must not have it.
inline char *textReaderSkip(char *s, unsigned char group)
{
    while (textReaderIs(*s, group))
    {
        ++s;
    }
    return s;
}

// Returns the first position from `s` on whose character is in the group. Stops
// at the zero only if the group has it.
inline char *textReaderFind(char *s, unsigned char group)
{
    while (!textReaderIs(*s, group))
    {
        ++s;
    }
    return s;
}

// Returns the position of the next <, or of the zero.
inline char *textReaderFindTag(char *s)
{
    while (*s != '<' && *s != '\0')
    {
        ++s;
    }
    return s;
}

// Returns the position after the first `ending` from `s` on, or nullptr when it
// does not come.
inline char *textReaderFindAfter(char *s, const char *ending)
{
    char *const found = std::strstr(s, ending);
    return found == nullptr ? nullptr : found + std::strlen(ending);
}

// The position of the zero at which the text ends.
inline char *textReaderTextEnd(char *s)
{
    return s + std::strlen(s);
}

// True when `start` comes next. It does not have a zero in it. Each byte is only
// looked at when those before it are right, so never one after the zero at the
// end of the text.
inline bool textReaderStartsWith(const char *s, std::string_view start)
{
    for (const char c : start)
    {
        if (*s++ != c)
        {
            return false;
        }
    }
    return true;
}

// Decoding makes a value shorter. `&lt;` becomes `<`, and three of the four
// bytes are left over. This class closes such gaps: it moves what comes after a
// gap to the left. It waits with that until the next gap or the end of the
// value, so every byte moves at most once.
class TextReaderGaps
{
  public:
    explicit TextReaderGaps(char *value) : m_value{value}, m_closedEnd{value}, m_open{value}
    {
    }

    // The bytes from `begin` to `end` are left over. Gaps have to be added in
    // the order of their positions.
    void add(char *begin, char *end)
    {
        close(begin);
        m_open = end;
    }

    // Closes the last gap. `s` is the end of the value as it is written in the
    // text. Returns its end after decoding.
    char *finish(char *s)
    {
        if (m_open == m_value)
        {
            // There were no gaps.
            return s;
        }
        close(s);
        // The reference &#0; puts a zero into the value. pugixml's strings end
        // at the first zero. A value with one always has a gap too, so only
        // values that have gaps are searched.
        void *const zero = std::memchr(m_value, 0, static_cast<std::size_t>(m_closedEnd - m_value));
        return zero == nullptr ? m_closedEnd : static_cast<char *>(zero);
    }

  private:
    void close(char *s)
    {
        const auto size = static_cast<std::size_t>(s - m_open);
        if (m_open != m_closedEnd)
        {
            std::memmove(m_closedEnd, m_open, size);
        }
        m_closedEnd += size;
    }

    char *const m_value;

    // The part of the value before m_closedEnd does not have gaps any more.
    char *m_closedEnd;

    // The end of the last gap. What comes after it has not moved yet.
    char *m_open;
};

// Returns 16 when the character is not a hexadecimal digit.
inline std::uint32_t textReaderDigit(char c)
{
    if (c >= '0' && c <= '9')
    {
        return static_cast<std::uint32_t>(c - '0');
    }
    if (c >= 'a' && c <= 'f')
    {
        return static_cast<std::uint32_t>(c - 'a' + 10);
    }
    if (c >= 'A' && c <= 'F')
    {
        return static_cast<std::uint32_t>(c - 'A' + 10);
    }
    return 16;
}

// `s` is at an &. If that begins a reference, such as &amp; or &#233;, this
// writes the character it stands for over it. Returns where to go on.
//
// Anything else stays as it is: an entity that the DOCTYPE declares, a number
// without digits or without a semicolon, or just an &. Then it goes on after
// the &, because what comes next may be the end of the value.
char *textReaderDecodeReference(char *s, TextReaderGaps &gaps)
{
    if (s[1] == '#')
    {
        const bool isHexadecimal = s[2] == 'x';
        const std::uint32_t base = isHexadecimal ? 16 : 10;
        char *const digits = s + (isHexadecimal ? 3 : 2);
        char *end = digits;
        // A number that does not fit in 32 bits loses its highest bits, as it
        // does in pugixml.
        std::uint32_t codePoint = 0;
        for (; textReaderDigit(*end) < base; ++end)
        {
            codePoint = codePoint * base + textReaderDigit(*end);
        }
        if (end == digits || *end != ';')
        {
            return s + 1;
        }
        ++end;
        char *const written = utf8Write(s, codePoint);
        // A character of two bytes takes at least &#x80; to write, which is six,
        // and one of four bytes takes at least &#65536; which is eight.
        assert(written <= end);
        gaps.add(written, end);
        return end;
    }

    struct Entity
    {
        std::string_view name;
        char character;
    };

    constexpr Entity entities[] = {{"amp;", '&'}, {"lt;", '<'}, {"gt;", '>'}, {"quot;", '"'}, {"apos;", '\''}};
    for (const Entity &entity : entities)
    {
        if (textReaderStartsWith(s + 1, entity.name))
        {
            char *const end = s + 1 + entity.name.size();
            *s = entity.character;
            gaps.add(s + 1, end);
            return end;
        }
    }
    return s + 1;
}

// `s` is at a carriage return, which is a line end alone or together with a
// line feed after it. Writes `replacement` in place of either. Returns where to
// go on.
inline char *textReaderDecodeLineEnd(char *s, char replacement, TextReaderGaps &gaps)
{
    *s++ = replacement;
    if (*s == '\n')
    {
        gaps.add(s, s + 1);
        ++s;
    }
    return s;
}

struct TextReaderDecoded
{
    // The end of the decoded value, which begins where it did before.
    char *valueEnd;

    // The position after the value and what ends it. Null when the end of the
    // document comes first.
    char *next;
};

// Decodes text up to the next < or the end of the document, and does not go
// over that < itself.
inline TextReaderDecoded textReaderDecodeText(char *s)
{
    TextReaderGaps gaps{s};
    for (;;)
    {
        s = textReaderFind(s, kTextReaderStopsText);
        switch (*s)
        {
        case '&':
            s = textReaderDecodeReference(s, gaps);
            break;
        case '\r':
            s = textReaderDecodeLineEnd(s, '\n', gaps);
            break;
        default:
            return {gaps.finish(s), s};
        }
    }
}

// Decodes an attribute value. `s` is after the opening quote.
inline TextReaderDecoded textReaderDecodeAttribute(char *s, char quote)
{
    TextReaderGaps gaps{s};
    for (;;)
    {
        s = textReaderFind(s, kTextReaderStopsAttribute);
        switch (*s)
        {
        case '&':
            s = textReaderDecodeReference(s, gaps);
            break;
        case '\r':
            s = textReaderDecodeLineEnd(s, ' ', gaps);
            break;
        case '\n':
        case '\t':
            *s++ = ' ';
            break;
        case '\0':
            return {nullptr, nullptr};
        default:
            if (*s == quote)
            {
                return {gaps.finish(s), s + 1};
            }
            // The other kind of quote does not end the value.
            ++s;
        }
    }
}

// Decodes a CDATA section. `s` is after the <![CDATA[. Only line ends are
// decoded.
inline TextReaderDecoded textReaderDecodeCdata(char *s)
{
    constexpr std::string_view ending = "]]>";
    TextReaderGaps gaps{s};
    for (;;)
    {
        s = textReaderFind(s, kTextReaderStopsCdata);
        switch (*s)
        {
        case '\r':
            s = textReaderDecodeLineEnd(s, '\n', gaps);
            break;
        case '\0':
            return {nullptr, nullptr};
        default:
            if (textReaderStartsWith(s, ending))
            {
                return {gaps.finish(s), s + ending.size()};
            }
            ++s;
        }
    }
}

ParseResult TextReader::openFile(const char *path)
{
    return start(textInputFromFile(path, m_input));
}

ParseResult TextReader::openString(std::string_view text)
{
    return start(textInputFromString(text, m_input));
}

ParseResult TextReader::openStream(std::istream &in)
{
    return start(textInputFromStream(in, m_input));
}

// Goes to the root element, when m_input has the document. `status` says
// whether it does.
ParseResult TextReader::start(ParseStatus status)
{
    m_result = ParseResult{};
    m_openElements.clear();
    m_copiedTexts.clear();
    goToEnd();

    if (status != ParseStatus::ok)
    {
        m_result.status = status;
        m_result.description = status == ParseStatus::fileNotFound ? "File was not found"
                               : status == ParseStatus::ioError    ? "Error reading from file/stream"
                                                                   : "Could not allocate memory";
        return m_result;
    }

    m_next = m_input.bytes.get();
    constexpr std::string_view byteOrderMark = "\xEF\xBB\xBF";
    if (textReaderStartsWith(m_next, byteOrderMark))
    {
        m_next += byteOrderMark.size();
    }
    goToNextTag();
    if (m_result && !atElement())
    {
        m_result.status = ParseStatus::malformed;
        m_result.offset = static_cast<std::ptrdiff_t>(m_input.size);
        m_result.description = "No document element found";
    }
    return m_result;
}

void TextReader::descend()
{
    switch (m_position)
    {
    case Position::beforeContent:
        goToNextTag();
        break;
    case Position::afterElement:
        // There is nothing in it. ascend() comes back to its name.
        m_openElements.push_back(m_name);
        goToEnd();
        break;
    case Position::end:
        break;
    }
}

void TextReader::next()
{
    if (m_position == Position::end)
    {
        return;
    }
    if (m_position == Position::beforeContent && !skipElements(m_openElements.size() - 1))
    {
        return;
    }
    goToNextTag();
}

void TextReader::ascend()
{
    if (m_position != Position::end || m_openElements.empty())
    {
        return;
    }
    m_name = m_openElements.back();
    m_openElements.pop_back();
    m_position = Position::afterElement;
}

void TextReader::goToEnd()
{
    m_position = Position::end;
    m_name = {};
    m_attributes.clear();
    m_text = {};
}

// Reads the next tag among the children of what is open. A start tag makes its
// element the current one. After the end tag, or at the end of the document, the
// reader is at the end.
void TextReader::goToNextTag()
{
    char *s = skipToTag(m_next);
    if (s == nullptr)
    {
        return;
    }
    if (*s != '\0' && s[1] != '/')
    {
        s = readStartTag<Mode::read>(s);
        m_next = s;
        return;
    }
    if (*s != '\0')
    {
        s = readEndTag(s);
        if (s == nullptr)
        {
            return;
        }
    }
    m_next = s;
    goToEnd();
}

// Goes over tags, and all that is between them, until only `depth` elements are
// open. Goes over one tag at least. An element has to be open before the call.
// Does not write to the text, so it can be read again afterwards. False after an
// error.
bool TextReader::skipElements(std::size_t depth)
{
    char *s = m_next;
    do
    {
        s = skipToTag(s);
        if (s == nullptr)
        {
            return false;
        }
        const bool isEndTag = s[1] == '/';
        s = isEndTag ? readEndTag(s) : readStartTag<Mode::skip>(s);
        if (s == nullptr)
        {
            return false;
        }
        if (isEndTag)
        {
            m_openElements.pop_back();
        }
    } while (m_openElements.size() > depth);
    m_next = s;
    return true;
}

// The first piece of text in the current element. Nearly always it comes right
// after the start tag, and is decoded where it is.
//
// It can also come after a child element: <a><b/>text</a>. To find it the reader
// has to go over that child, and then come back, because the caller has not seen
// the child yet. So the reader will go over the text a second time, and the text
// has to stay as it is until then. It is copied, and the copy is decoded. Valid
// MusicXML does not have elements with both, so this hardly ever happens.
//
// An element with children and without text makes the reader go over all of them
// to find that out. So it is slow to ask every element of a document for its
// text, since each level of nesting goes over the rest again.
std::string_view TextReader::text()
{
    if (m_position != Position::beforeContent || m_isTextKnown)
    {
        return m_text;
    }
    m_isTextKnown = true;

    // Look for the first piece. When the loop ends, `s` is where it begins.
    char *s = m_next;
    char *firstChild = nullptr;
    bool isCdata = false;
    for (;;)
    {
        char *const tag = textReaderSkip(s, kTextReaderSpace);
        if (*tag != '<' && *tag != '\0')
        {
            // The space before the text is a part of it.
            break;
        }
        const char kind = *tag == '\0' ? '\0' : tag[1];
        if (kind == '!' && tag[2] == '[')
        {
            s = findCdataContent(tag);
            if (s == nullptr)
            {
                return {};
            }
            isCdata = true;
            break;
        }
        if (kind == '!')
        {
            s = skipAfterExclamationMark(tag);
        }
        else if (kind == '?')
        {
            s = skipInstruction(tag);
        }
        else if (textReaderIs(kind, kTextReaderNameStart))
        {
            if (firstChild == nullptr)
            {
                firstChild = tag;
            }
            m_next = tag;
            s = skipElements(m_openElements.size()) ? m_next : nullptr;
        }
        else
        {
            // The end tag, the end of the document or something malformed. There
            // is no text. Whoever reads on from here finds the error.
            m_next = firstChild != nullptr ? firstChild : tag;
            return {};
        }
        if (s == nullptr)
        {
            return {};
        }
    }

    char *value = s;
    if (firstChild != nullptr)
    {
        // The copy has a zero at its end too. That ends a run of text as well as
        // a < does, so the < does not have to be copied. The ]]> does.
        char *end = isCdata ? textReaderFindAfter(s, "]]>") : textReaderFindTag(s);
        end = end == nullptr ? textReaderTextEnd(s) : end;
        value = m_copiedTexts.emplace_front(s, end).data();
    }
    const TextReaderDecoded decoded = isCdata ? textReaderDecodeCdata(value) : textReaderDecodeText(value);
    if (decoded.next == nullptr)
    {
        fail(kTextReaderBadCdata, s);
        return {};
    }
    m_text = std::string_view{value, static_cast<std::size_t>(decoded.valueEnd - value)};
    if (firstChild != nullptr)
    {
        m_next = firstChild;
    }
    else
    {
        m_next = isCdata ? decoded.next : afterText(decoded.next);
    }
    return m_text;
}

// Goes over everything up to the next start or end tag. Returns the position of
// its <, or of the zero at the end of the document. The document must not end
// when an element is open.
char *TextReader::skipToTag(char *s)
{
    while (s != nullptr && *s != '\0')
    {
        if (*s != '<')
        {
            s = textReaderSkip(s, kTextReaderSpace);
            if (*s != '<' && *s != '\0')
            {
                s = afterText(textReaderFindTag(s));
            }
        }
        else if (s[1] == '/' || textReaderIs(s[1], kTextReaderNameStart))
        {
            return s;
        }
        else if (s[1] == '!')
        {
            s = skipAfterExclamationMark(s);
        }
        else if (s[1] == '?')
        {
            s = skipInstruction(s);
        }
        else
        {
            return fail("Could not determine tag type", s + 1);
        }
    }
    if (s != nullptr && !m_openElements.empty())
    {
        return fail(kTextReaderMismatch, s);
    }
    return s;
}

// Where to go on after text that is not only space. `s` is after the text, at a
// < or at the end of the document.
//
// This is there for a document that ends with a < after text in an element, such
// as <a>x<. pugixml does not look at that < and says that <a> is not closed. In
// <a>< and in x< it says that it does not know what kind of tag it is.
char *TextReader::afterText(char *s) const
{
    return *s == '<' && s[1] == '\0' && !m_openElements.empty() ? s + 1 : s;
}

// Goes over a comment, a CDATA section or a DOCTYPE. `s` is at the < and an
// exclamation mark follows.
char *TextReader::skipAfterExclamationMark(char *s)
{
    char *const content = s + 2;
    if (*content == '-')
    {
        if (content[1] != '-')
        {
            return fail(kTextReaderBadComment, content + 1);
        }
        char *const next = textReaderFindAfter(content + 2, "-->");
        return next != nullptr ? next : fail(kTextReaderBadComment, textReaderTextEnd(content));
    }
    if (*content == '[')
    {
        char *const cdata = findCdataContent(s);
        if (cdata == nullptr)
        {
            return nullptr;
        }
        char *const next = textReaderFindAfter(cdata, "]]>");
        return next != nullptr ? next : fail(kTextReaderBadCdata, cdata);
    }
    if (textReaderStartsWith(content, "DOCTYPE"))
    {
        // It has to come before the root, or after it.
        return m_openElements.empty() ? skipDoctype(s) : fail(kTextReaderBadDoctype, s);
    }
    return fail("Could not determine tag type", content);
}

// `s` is at a <![ and the rest of <![CDATA[ has to follow. Returns the position
// after that, where the content begins.
char *TextReader::findCdataContent(char *s)
{
    s += 3;
    for (const char c : std::string_view{"CDATA["})
    {
        if (*s != c)
        {
            return fail(kTextReaderBadCdata, s);
        }
        ++s;
    }
    return s;
}

// Goes over a DOCTYPE. `s` is at its <. It ends at a >, but it can have other
// things in it that have a > of their own:
//
//     <!DOCTYPE a [ <!ENTITY b "c>"> <!-- > --> <?d > ?> <![IGNORE[ > ]]> ]>
char *TextReader::skipDoctype(char *s)
{
    // The number of declarations, such as the ENTITY, that are open.
    std::size_t depth = 0;
    s += 2;
    while (*s != '\0')
    {
        if (s[0] == '<' && s[1] == '!' && s[2] == '[')
        {
            s = skipDoctypeSection(s);
        }
        else if (s[0] == '<' && s[1] == '!' && s[2] != '-')
        {
            ++depth;
            s += 2;
        }
        else if (*s == '<' || *s == '"' || *s == '\'')
        {
            s = skipDoctypeQuoteOrComment(s);
        }
        else
        {
            if (*s == '>')
            {
                if (depth == 0)
                {
                    return s + 1;
                }
                --depth;
            }
            ++s;
        }
        if (s == nullptr)
        {
            return nullptr;
        }
    }
    return fail(kTextReaderBadDoctype, s);
}

// Goes over a quoted string, a processing instruction or a comment in a DOCTYPE.
// Nothing else can begin with a quote or a < there.
char *TextReader::skipDoctypeQuoteOrComment(char *s)
{
    char *next = nullptr;
    if (*s == '"' || *s == '\'')
    {
        char *const closingQuote = std::strchr(s + 1, *s);
        next = closingQuote != nullptr ? closingQuote + 1 : nullptr;
    }
    else if (textReaderStartsWith(s, "<?"))
    {
        next = textReaderFindAfter(s + 2, "?>");
    }
    else if (textReaderStartsWith(s, "<!--"))
    {
        next = textReaderFindAfter(s + 4, "-->");
    }
    else
    {
        return fail(kTextReaderBadDoctype, s);
    }
    return next != nullptr ? next : fail(kTextReaderBadDoctype, textReaderTextEnd(s));
}

// Goes over a section in a DOCTYPE that begins with <![ and ends with ]]>. Such
// sections can be inside each other.
char *TextReader::skipDoctypeSection(char *s)
{
    std::size_t depth = 0;
    while (*s != '\0')
    {
        if (textReaderStartsWith(s, "<!["))
        {
            ++depth;
            s += 3;
        }
        else if (textReaderStartsWith(s, "]]>"))
        {
            --depth;
            s += 3;
            if (depth == 0)
            {
                return s;
            }
        }
        else
        {
            ++s;
        }
    }
    return fail(kTextReaderBadDoctype, s);
}

// Goes over a processing instruction, such as <?name anything?>. The XML
// declaration looks like one, and is treated like one wherever it is.
char *TextReader::skipInstruction(char *s)
{
    char *const name = s + 2;
    if (!textReaderIs(*name, kTextReaderNameStart))
    {
        return fail(kTextReaderBadInstruction, name);
    }
    char *const next = textReaderFindAfter(name, "?>");
    return next != nullptr ? next : fail(kTextReaderBadInstruction, textReaderTextEnd(name));
}

// `s` is at the < of a start tag. With Mode::read the element becomes the
// current one.
template <TextReader::Mode mode> char *TextReader::readStartTag(char *s)
{
    char *const nameBegin = s + 1;
    s = textReaderSkip(nameBegin, kTextReaderName);
    const std::string_view name{nameBegin, static_cast<std::size_t>(s - nameBegin)};
    if constexpr (mode == Mode::read)
    {
        m_attributes.clear();
    }

    if (textReaderIs(*s, kTextReaderSpace))
    {
        s = readAttributes<mode>(s);
        if (s == nullptr)
        {
            return nullptr;
        }
    }
    else if (*s != '>' && *s != '/')
    {
        // pugixml has already gone over the wrong character, unless there is
        // none.
        return fail(kTextReaderBadStartTag, *s == '\0' ? s : s + 1);
    }

    const bool isEmptyElement = *s == '/';
    if (isEmptyElement)
    {
        ++s;
        if (*s != '>')
        {
            return fail(kTextReaderBadStartTag, s);
        }
    }
    else
    {
        m_openElements.push_back(name);
    }

    if constexpr (mode == Mode::read)
    {
        m_position = isEmptyElement ? Position::afterElement : Position::beforeContent;
        m_name = name;
        m_text = {};
        m_isTextKnown = false;
    }
    return s + 1;
}

// `s` is after the name in a start tag, at a space. Returns the position of the
// / or the > after the attributes.
template <TextReader::Mode mode> char *TextReader::readAttributes(char *s)
{
    for (;;)
    {
        s = textReaderSkip(s, kTextReaderSpace);
        if (*s == '/' || *s == '>')
        {
            return s;
        }
        if (!textReaderIs(*s, kTextReaderNameStart))
        {
            return fail(kTextReaderBadStartTag, s);
        }

        char *const name = s;
        s = textReaderSkip(s, kTextReaderName);
        char *const nameEnd = s;
        s = textReaderSkip(s, kTextReaderSpace);
        if (*s != '=')
        {
            // pugixml has already gone over the wrong character. It does that
            // even when there is none, so the offset can be after the zero at
            // the end.
            return fail(kTextReaderBadAttribute, s + 1);
        }
        s = textReaderSkip(s + 1, kTextReaderSpace);
        if (*s != '"' && *s != '\'')
        {
            return fail(kTextReaderBadAttribute, s);
        }

        const char quote = *s;
        char *const value = s + 1;
        if constexpr (mode == Mode::read)
        {
            const TextReaderDecoded decoded = textReaderDecodeAttribute(value, quote);
            if (decoded.next == nullptr)
            {
                return fail(kTextReaderBadAttribute, value);
            }
            m_attributes.push_back({{name, static_cast<std::size_t>(nameEnd - name)},
                                    {value, static_cast<std::size_t>(decoded.valueEnd - value)}});
            s = decoded.next;
        }
        else
        {
            s = value;
            while (*s != quote && *s != '\0')
            {
                ++s;
            }
            if (*s == '\0')
            {
                return fail(kTextReaderBadAttribute, value);
            }
            ++s;
        }

        // There has to be something between two attributes.
        if (textReaderIs(*s, kTextReaderNameStart))
        {
            return fail(kTextReaderBadAttribute, s);
        }
    }
}

// `s` is at the < of an end tag, which has to be the one of the innermost open
// element. Does not take that off m_openElements.
char *TextReader::readEndTag(char *s)
{
    char *const name = s + 2;
    if (m_openElements.empty() || !textReaderStartsWith(name, m_openElements.back()))
    {
        return fail(kTextReaderMismatch, name);
    }
    s = name + m_openElements.back().size();
    if (textReaderIs(*s, kTextReaderName))
    {
        // The name goes on, so it is another one.
        return fail(kTextReaderMismatch, name);
    }
    s = textReaderSkip(s, kTextReaderSpace);
    return *s == '>' ? s + 1 : fail("Error parsing end element tag", s);
}

// Records what is wrong at the position `where`, and goes to the end for good.
// Always returns nullptr, so that a function can return what this returns.
char *TextReader::fail(const char *description, const char *where)
{
    m_result.status = ParseStatus::malformed;
    m_result.offset = where - m_input.bytes.get();
    if (static_cast<std::size_t>(m_result.offset) == m_input.size)
    {
        // pugixml reports an error at the end of the text one byte before it.
        --m_result.offset;
    }
    m_result.description = description;
    m_openElements.clear();
    goToEnd();
    return nullptr;
}

} // namespace mx::xml
