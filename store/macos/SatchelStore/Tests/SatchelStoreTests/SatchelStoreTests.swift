import XCTest
import CryptoKit
@testable import SatchelStore

final class SatchelStoreTests: XCTestCase {
    func testBITERejectsShortAndBadMagicFiles() {
        XCTAssertThrowsError(try BiteInfo.inspect(Data([0x4d, 0x41])))
        XCTAssertThrowsError(try BiteInfo.inspect(Data(repeating: 0, count: 128)))
    }

    func testValidBITEHeaderAndArenaBounds() throws {
        var data = Data(repeating: 0, count: 132)
        data.replaceSubrange(0..<4, with: Data([0x4d, 0x41, 0x50, 0x50]))
        func put16(_ value: UInt16, _ offset: Int) { data[offset] = UInt8(value & 0xff); data[offset + 1] = UInt8(value >> 8) }
        func put32(_ value: UInt32, _ offset: Int) {
            for i in 0..<4 { data[offset + i] = UInt8((value >> (i * 8)) & 0xff) }
        }
        put16(2, 4); put16(1, 6); put32(128, 8); put32(4, 12); put32(0, 16); put32(0, 20); put32(0, 24)
        let info = try BiteInfo.inspect(data)
        XCTAssertEqual(info.format, 2); XCTAssertEqual(info.imageBytes, 4); XCTAssertEqual(info.arenaBytes, 4)
        put32(16 * 1024 + 1, 12)
        data.append(contentsOf: Data(repeating: 0, count: 16 * 1024 + 1 - 4))
        XCTAssertThrowsError(try BiteInfo.inspect(data))
    }

    func testPackageVerifierChecksSizeDigestAndBITE() throws {
        var data = Data(repeating: 0, count: 132)
        data.replaceSubrange(0..<4, with: Data([0x4d, 0x41, 0x50, 0x50]))
        func put16(_ value: UInt16, _ offset: Int) { data[offset] = UInt8(value & 0xff); data[offset + 1] = UInt8(value >> 8) }
        func put32(_ value: UInt32, _ offset: Int) {
            for i in 0..<4 { data[offset + i] = UInt8((value >> (i * 8)) & 0xff) }
        }
        put16(2, 4); put16(1, 6); put32(128, 8); put32(4, 12)
        let digest = SHA256.hash(data: data).map { String(format: "%02x", $0) }.joined()
        let package = DepotPackage(name: "Test", version: "1.0.0", kind: "mapp", file: "TEST.bite",
            url: URL(string: "https://example.invalid/TEST.bite")!, size: data.count, sha256: digest,
            description: "Test package", publisher: "Tests", source: URL(string: "https://example.invalid/source")!)
        XCTAssertEqual(try PackageVerifier.verify(data, for: package).imageBytes, 4)
        var wrongDigest = package
        wrongDigest = DepotPackage(name: package.name, version: package.version, kind: package.kind, file: package.file,
            url: package.url, size: package.size, sha256: String(repeating: "0", count: 64),
            description: package.description, publisher: package.publisher, source: package.source)
        XCTAssertThrowsError(try PackageVerifier.verify(data, for: wrongDigest))
        XCTAssertThrowsError(try PackageVerifier.verify(Data(data.dropLast()), for: package))
    }

    func testCatalogBundledResourceDecodes() throws {
        let url = Bundle.module.url(forResource: "DepotCatalog", withExtension: "json")
        XCTAssertNotNil(url)
        let data = try Data(contentsOf: try XCTUnwrap(url))
        let catalog = try JSONDecoder().decode(DepotCatalog.self, from: data)
        XCTAssertEqual(catalog.name, "Satchel Depot")
        XCTAssertEqual(catalog.schema, 1)
        XCTAssertFalse(catalog.packages.isEmpty)
    }
}
