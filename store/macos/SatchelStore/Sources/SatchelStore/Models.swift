import CryptoKit
import Foundation

struct DepotCatalog: Decodable {
    let schema: Int
    let name: String
    let packages: [DepotPackage]
}

struct DepotPackage: Decodable, Identifiable, Hashable {
    let name: String
    let version: String
    let kind: String
    let file: String
    let url: URL
    let size: Int
    let sha256: String
    let description: String
    let publisher: String
    let source: URL

    var id: String { "\(name.lowercased())-\(version)" }
    var category: String {
        let value = (name + " " + description).lowercased()
        if value.contains("game") || value.contains("puzzle") || value.contains("courier") { return "Games" }
        if value.contains("calc") || value.contains("number") || value.contains("unit") { return "Calculators" }
        if value.contains("editor") || value.contains("note") || value.contains("text") { return "Productivity" }
        return "Utilities"
    }
}

enum StoreError: LocalizedError {
    case invalidCatalog
    case invalidPackageURL
    case sizeMismatch(expected: Int, actual: Int)
    case digestMismatch(expected: String, actual: String)
    case unsupportedBite(String)
    case existingFileConflict(URL)
    case processFailed(String)

    var errorDescription: String? {
        switch self {
        case .invalidCatalog: return "The catalog is not a valid Satchel Depot manifest."
        case .invalidPackageURL: return "The package URL must use HTTPS."
        case let .sizeMismatch(expected, actual): return "Package size mismatch: expected \(expected) bytes, received \(actual)."
        case let .digestMismatch(expected, actual): return "SHA-256 mismatch. Expected \(expected), received \(actual)."
        case let .unsupportedBite(reason): return "Invalid BITE package: \(reason)"
        case let .existingFileConflict(url): return "A different file already exists at \(url.path). It was not overwritten."
        case let .processFailed(message): return message
        }
    }
}

struct BiteInfo {
    let format: UInt16
    let kind: UInt16
    let imageBytes: UInt32
    let bssBytes: UInt32
    let entryOffset: UInt32
    let relocationCount: UInt32
    let name: String
    let abiVersion: UInt32?

    var arenaBytes: UInt64 { UInt64(imageBytes) + UInt64(bssBytes) }

    static func inspect(_ data: Data) throws -> BiteInfo {
        guard data.count >= 60 else { throw StoreError.unsupportedBite("file is shorter than the v1 header") }
        guard data.prefix(4) == Data([0x4d, 0x41, 0x50, 0x50]) else { throw StoreError.unsupportedBite("bad MAPP magic") }
        func u16(_ offset: Int) -> UInt16 { UInt16(data[offset]) | (UInt16(data[offset + 1]) << 8) }
        func u32(_ offset: Int) -> UInt32 {
            UInt32(data[offset]) | (UInt32(data[offset + 1]) << 8) |
            (UInt32(data[offset + 2]) << 16) | (UInt32(data[offset + 3]) << 24)
        }
        let format = u16(4), kind = u16(6), headerSize = Int(u32(8))
        let image = u32(12), bss = u32(16), entry = u32(20), relocations = u32(24)
        let expectedHeader = format == 1 ? 60 : (format == 2 ? 128 : 0)
        guard expectedHeader != 0, headerSize == expectedHeader else { throw StoreError.unsupportedBite("unsupported format/header size") }
        let (relocBytes, overflow) = Int(relocations).multipliedReportingOverflow(by: 4)
        guard !overflow else { throw StoreError.unsupportedBite("relocation table overflow") }
        let (payloadStart, addOverflow) = headerSize.addingReportingOverflow(relocBytes)
        let (expectedSize, sizeOverflow) = payloadStart.addingReportingOverflow(Int(image))
        guard !addOverflow, !sizeOverflow, expectedSize == data.count else { throw StoreError.unsupportedBite("declared image length does not match file length") }
        guard kind == 1 || kind == 2 else { throw StoreError.unsupportedBite("unknown executable kind") }
        guard UInt64(image) + UInt64(bss) <= 16 * 1024 else { throw StoreError.unsupportedBite("image exceeds the 16 KiB application arena") }
        guard entry < image else { throw StoreError.unsupportedBite("entry point is outside the image") }
        let nameData = data[28..<60].prefix { $0 != 0 }
        let name = String(decoding: nameData, as: UTF8.self)
        let abi = format == 2 ? u32(60) : nil
        return BiteInfo(format: format, kind: kind, imageBytes: image, bssBytes: bss,
                        entryOffset: entry, relocationCount: relocations, name: name, abiVersion: abi)
    }
}


enum PackageVerifier {
    static func verify(_ data: Data, for package: DepotPackage) throws -> BiteInfo {
        guard data.count == package.size else {
            throw StoreError.sizeMismatch(expected: package.size, actual: data.count)
        }
        let digest = SHA256.hash(data: data).map { String(format: "%02x", $0) }.joined()
        guard digest.caseInsensitiveCompare(package.sha256) == .orderedSame else {
            throw StoreError.digestMismatch(expected: package.sha256, actual: digest)
        }
        let info = try BiteInfo.inspect(data)
        guard info.kind == 1 else {
            throw StoreError.unsupportedBite("Depot currently expects native BITE applications")
        }
        return info
    }
}
