// MusicXML Class Library
// Copyright (c) by Matthew James Briggs
// Distributed under the MIT License

#include "mx/impl/DynamicsWriter.h"
#include "mx/core/generated/Dynamics.h"
#include "mx/core/generated/DynamicsChoice.h"
#include "mx/core/generated/Empty.h"
#include "mx/core/generated/OtherText.h"
#include "mx/core/generated/SmuflGlyphName.h"
#include "mx/core/generated/Tenths.h"
#include "mx/impl/MarkDataFunctions.h"
#include "mx/utility/Throw.h"

namespace mx
{
namespace impl
{

core::DynamicsChoice dynamicsWriterMakeChoice(core::DynamicsChoice::Kind kind, const std::string &otherName,
                                              const std::optional<std::string> &smufl)
{
    using K = core::DynamicsChoice::Kind;
    switch (kind)
    {
    case K::p:
        return core::DynamicsChoice::p(core::Empty{});
    case K::pp:
        return core::DynamicsChoice::pp(core::Empty{});
    case K::ppp:
        return core::DynamicsChoice::ppp(core::Empty{});
    case K::pppp:
        return core::DynamicsChoice::pppp(core::Empty{});
    case K::ppppp:
        return core::DynamicsChoice::ppppp(core::Empty{});
    case K::pppppp:
        return core::DynamicsChoice::pppppp(core::Empty{});
    case K::f:
        return core::DynamicsChoice::f(core::Empty{});
    case K::ff:
        return core::DynamicsChoice::ff(core::Empty{});
    case K::fff:
        return core::DynamicsChoice::fff(core::Empty{});
    case K::ffff:
        return core::DynamicsChoice::ffff(core::Empty{});
    case K::fffff:
        return core::DynamicsChoice::fffff(core::Empty{});
    case K::ffffff:
        return core::DynamicsChoice::ffffff(core::Empty{});
    case K::mp:
        return core::DynamicsChoice::mp(core::Empty{});
    case K::mf:
        return core::DynamicsChoice::mf(core::Empty{});
    case K::sf:
        return core::DynamicsChoice::sf(core::Empty{});
    case K::sfp:
        return core::DynamicsChoice::sfp(core::Empty{});
    case K::sfpp:
        return core::DynamicsChoice::sfpp(core::Empty{});
    case K::fp:
        return core::DynamicsChoice::fp(core::Empty{});
    case K::rf:
        return core::DynamicsChoice::rf(core::Empty{});
    case K::rfz:
        return core::DynamicsChoice::rfz(core::Empty{});
    case K::sfz:
        return core::DynamicsChoice::sfz(core::Empty{});
    case K::sffz:
        return core::DynamicsChoice::sffz(core::Empty{});
    case K::fz:
        return core::DynamicsChoice::fz(core::Empty{});
    case K::n:
        return core::DynamicsChoice::n(core::Empty{});
    case K::pf:
        return core::DynamicsChoice::pf(core::Empty{});
    case K::sfzp:
        return core::DynamicsChoice::sfzp(core::Empty{});
    case K::otherDynamics: {
        core::OtherText ot;
        ot.setValue(otherName);
        if (smufl.has_value())
        {
            ot.setSmufl(core::SmuflGlyphName{*smufl});
        }
        return core::DynamicsChoice::otherDynamics(std::move(ot));
    }
    default:
        return core::DynamicsChoice::p(core::Empty{});
    }
}

DynamicsWriter::DynamicsWriter(const api::MarkData &inMark, MeasureCursor inCursor, core::PackContext &packContext,
                               DiagnosticsContext diagnostics)
    : myMarkData{inMark}, myCursor{inCursor}, myPackContext{packContext}, myConverter{},
      myDiagnostics{std::move(diagnostics)}
{
    MX_ASSERT(isMarkDynamic(inMark.markType));
}

core::Dynamics DynamicsWriter::getDynamics() const
{
    core::Dynamics dyn{myPackContext};
    if (myMarkData.choice.isDynamic())
    {
        dyn.addChoice(dynamicsWriterMakeChoice(myConverter.convert(myMarkData.choice.dynamic()), {}, {}));
    }
    else
    {
        for (const auto &component : myMarkData.choice.compoundDynamics().components)
        {
            if (component.isOther())
            {
                const auto other = component.other();
                dyn.addChoice(
                    dynamicsWriterMakeChoice(core::DynamicsChoice::Kind::otherDynamics, other.text, other.smufl));
            }
            else
            {
                dyn.addChoice(dynamicsWriterMakeChoice(myConverter.convert(component.standard()), {}, {}));
            }
        }
    }
    impl::setAttributesFromMarkData(myMarkData, dyn);
    return dyn;
}
} // namespace impl
} // namespace mx
