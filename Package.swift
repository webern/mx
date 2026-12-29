// swift-tools-version: 5.9
import PackageDescription

// This is mx's SOURCE manifest: `Mx` compiles from this checkout, so sibling
// development (a consumer using `.package(path:)`) needs no environment setup,
// and non-Apple hosts can build. Every tip of main carries this manifest.
//
// Released versions resolve differently: a consumer depending on
// `from: "X.Y.Z"` checks out the tagged release commit, which carries a
// machine-generated binary-default manifest (an XCFramework binaryTarget)
// interpolated from .github/release/Package.swift.template by the
// release-build workflow. That manifest exists only at tagged release commits,
// never at a tip of main.
//
// KEEP IN SYNC: the target below must stay byte-for-byte identical to
// mxSourceTarget in .github/release/Package.swift.template, so a release built
// from source is the same build a sibling checkout gets.

// SPM globs every C++ translation unit under `src` (all of which live in
// `src/private`), minus two groups. The Catch2 runner, the test suites, mxbench
// and the example programs are the only files carrying their own main(). The
// tests' copy of pugixml (`mxpugi`) and the pugixml backend, which uses it, are
// not a part of mx: exclude both or neither, or the link fails. The public
// surface is the mx::api headers under `src/include`; `src/private` is added to
// the internal header search path so the model can include `mx/core/...`, the
// same include root the CMake build exposes.
let mxTarget: Target = .target(
    name: "Mx",
    path: "src",
    exclude: [
        "private/cpul",
        "private/mxtest",
        "private/mxbench",
        "private/mx/examples",
        "private/mx/xml/pugixml",
        "private/mxpugi",
    ],
    publicHeadersPath: "include",
    cxxSettings: [
        .headerSearchPath("private"),
    ]
)

let package = Package(
    name: "mx",
    products: [
        .library(name: "Mx", targets: ["Mx"]),
    ],
    targets: [mxTarget],
    cxxLanguageStandard: .cxx20
)
