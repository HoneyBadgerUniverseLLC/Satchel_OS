// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "SatchelStore",
    platforms: [.macOS(.v13)],
    products: [.executable(name: "SatchelStore", targets: ["SatchelStore"])],
    targets: [
        .executableTarget(
            name: "SatchelStore",
            resources: [.process("Resources")]
        ),
        .testTarget(name: "SatchelStoreTests", dependencies: ["SatchelStore"])
    ]
)
