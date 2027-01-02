import CryptoKit
import Combine
import Foundation

@MainActor
final class DepotService: ObservableObject {
    @Published private(set) var packages: [DepotPackage] = []
    @Published private(set) var isRefreshing = false
    @Published private(set) var status = "Loading bundled catalog"
    @Published var errorMessage: String?
    @Published private(set) var lastUpdated: Date?

    // Move this to the stable default branch after the ecosystem integration is merged.
    private let catalogURL = URL(string: "https://raw.githubusercontent.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/integration/satchel-ecosystem-1.0/tools/hub/depot-approved.json")!

    func loadBundledCatalog() {
        guard let url = Bundle.module.url(forResource: "DepotCatalog", withExtension: "json"),
              let data = try? Data(contentsOf: url), let catalog = try? Self.decodeCatalog(data) else {
            status = "Bundled catalog unavailable"
            return
        }
        packages = catalog.packages
        status = "Bundled catalog · offline"
    }

    func refresh() async {
        guard !isRefreshing else { return }
        isRefreshing = true
        defer { isRefreshing = false }
        do {
            var request = URLRequest(url: catalogURL)
            request.cachePolicy = .reloadIgnoringLocalCacheData
            request.timeoutInterval = 20
            request.setValue("SatchelStore/0.1", forHTTPHeaderField: "User-Agent")
            let (data, response) = try await URLSession.shared.data(for: request)
            guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode) else {
                throw StoreError.invalidCatalog
            }
            let catalog = try Self.decodeCatalog(data)
            packages = catalog.packages
            lastUpdated = Date()
            status = "Depot catalog refreshed · \(packages.count) apps"
            errorMessage = nil
        } catch {
            status = "Offline catalog · refresh failed"
            errorMessage = error.localizedDescription
        }
    }

    func download(_ package: DepotPackage) async -> URL? {
        do {
            guard package.url.scheme?.lowercased() == "https" else { throw StoreError.invalidPackageURL }
            var request = URLRequest(url: package.url)
            request.timeoutInterval = 45
            request.setValue("SatchelStore/0.1", forHTTPHeaderField: "User-Agent")
            let (data, response) = try await URLSession.shared.data(for: request)
            guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode) else {
                throw StoreError.invalidPackageURL
            }
            let info = try PackageVerifier.verify(data, for: package)
            _ = info
            let safeName = package.name.replacingOccurrences(of: "[^A-Za-z0-9_-]", with: "_", options: .regularExpression)
            let folder = FileManager.default.homeDirectoryForCurrentUser
                .appendingPathComponent("Downloads/Satchel Depot", isDirectory: true)
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            let destination = folder.appendingPathComponent("\(safeName)-\(package.version).bite")
            if FileManager.default.fileExists(atPath: destination.path) {
                let existing = try Data(contentsOf: destination)
                let existingHash = SHA256.hash(data: existing).map { String(format: "%02x", $0) }.joined()
                guard existingHash == package.sha256.lowercased() else { throw StoreError.existingFileConflict(destination) }
                status = "Already downloaded and verified: \(destination.lastPathComponent)"
                return destination
            }
            try data.write(to: destination, options: .atomic)
            status = "Verified and downloaded: \(destination.lastPathComponent)"
            errorMessage = nil
            return destination
        } catch {
            errorMessage = error.localizedDescription
            return nil
        }
    }

    private static func decodeCatalog(_ data: Data) throws -> DepotCatalog {
        let catalog = try JSONDecoder().decode(DepotCatalog.self, from: data)
        guard catalog.schema == 1, catalog.name == "Satchel Depot", catalog.packages.count <= 16,
              catalog.packages.allSatisfy({ $0.url.scheme?.lowercased() == "https" && $0.size > 0 && $0.sha256.count == 64 }) else {
            throw StoreError.invalidCatalog
        }
        return catalog
    }
}
