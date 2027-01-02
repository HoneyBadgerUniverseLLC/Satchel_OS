import AppKit
import SwiftUI

struct ContentView: View {
    @StateObject private var depot = DepotService()
    @State private var selectedCategory = "All Applications"
    @State private var selectedPackageID: String?
    @State private var searchText = ""
    @State private var isDownloading = false
    @State private var showDeveloperTools = false
    @State private var downloadLocation: String?

    private let categories = ["All Applications", "Calculators", "Games", "Productivity", "Utilities"]

    private var visiblePackages: [DepotPackage] {
        depot.packages.filter { package in
            let categoryMatches = selectedCategory == "All Applications" || package.category == selectedCategory
            let query = searchText.trimmingCharacters(in: .whitespacesAndNewlines)
            let searchMatches = query.isEmpty || package.name.localizedCaseInsensitiveContains(query) ||
                package.description.localizedCaseInsensitiveContains(query) || package.publisher.localizedCaseInsensitiveContains(query)
            return categoryMatches && searchMatches
        }.sorted { $0.name.localizedCaseInsensitiveCompare($1.name) == .orderedAscending }
    }

    private var selectedPackage: DepotPackage? {
        depot.packages.first { $0.id == selectedPackageID }
    }

    var body: some View {
        NavigationSplitView {
            List(categories, id: \.self, selection: $selectedCategory) { category in
                Label(category, systemImage: icon(for: category)).tag(category)
            }
            .navigationTitle("Satchel Store")
            .listStyle(.sidebar)
        } content: {
            List(selection: $selectedPackageID) {
                Section("Satchel Depot · \(visiblePackages.count)") {
                    ForEach(visiblePackages) { package in
                        PackageRow(package: package).tag(package.id)
                    }
                }
            }
            .searchable(text: $searchText, prompt: "Search applications")
            .navigationTitle("Applications")
            .toolbar {
                ToolbarItem {
                    Button { Task { await depot.refresh() } } label: {
                        if depot.isRefreshing { ProgressView().controlSize(.small) }
                        else { Label("Refresh catalog", systemImage: "arrow.clockwise") }
                    }
                    .disabled(depot.isRefreshing)
                    .help("Refresh the approved Satchel Depot catalog")
                }
            }
        } detail: {
            if let package = selectedPackage {
                PackageDetail(package: package, isDownloading: $isDownloading,
                              downloadLocation: $downloadLocation) {
                    Task {
                        isDownloading = true
                        downloadLocation = nil
                        if let url = await depot.download(package) { downloadLocation = url.path }
                        isDownloading = false
                    }
                }
            } else {
                EmptyStoreDetail()
            }
        }
        .safeAreaInset(edge: .bottom) {
            HStack(spacing: 8) {
                Circle().fill(depot.errorMessage == nil ? Color.green : Color.orange).frame(width: 7, height: 7)
                Text(depot.status).font(.caption).foregroundStyle(.secondary)
                Spacer()
                Button(showDeveloperTools ? "Hide Developer Tools" : "Developer Tools") {
                    showDeveloperTools.toggle()
                }.buttonStyle(.link)
            }
            .padding(.horizontal, 14).padding(.vertical, 8)
            .background(.bar)
        }
        .frame(minWidth: 900, minHeight: 580)
        .task {
            depot.loadBundledCatalog()
            await depot.refresh()
        }
        .sheet(isPresented: $showDeveloperTools) {
            DeveloperToolsView().frame(minWidth: 720, minHeight: 520)
        }
        .alert("Satchel Store", isPresented: Binding(get: { depot.errorMessage != nil }, set: { if !$0 { depot.errorMessage = nil } })) {
            Button("OK", role: .cancel) { depot.errorMessage = nil }
        } message: { Text(depot.errorMessage ?? "") }
    }

    private func icon(for category: String) -> String {
        switch category {
        case "Calculators": return "function"
        case "Games": return "gamecontroller"
        case "Productivity": return "checklist"
        case "Utilities": return "wrench.and.screwdriver"
        default: return "square.grid.2x2"
        }
    }
}

private struct PackageRow: View {
    let package: DepotPackage
    var body: some View {
        HStack(spacing: 12) {
            Image(systemName: "app.dashed").font(.title2).frame(width: 38, height: 38)
                .background(.quaternary, in: RoundedRectangle(cornerRadius: 9))
            VStack(alignment: .leading, spacing: 3) {
                Text(package.name).font(.headline)
                Text(package.description).font(.caption).foregroundStyle(.secondary).lineLimit(2)
            }
            Spacer(minLength: 4)
            Text(package.version).font(.caption.monospaced()).foregroundStyle(.tertiary)
        }.padding(.vertical, 4)
    }
}

private struct PackageDetail: View {
    let package: DepotPackage
    @Binding var isDownloading: Bool
    @Binding var downloadLocation: String?
    let onDownload: () -> Void

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                HStack(alignment: .top, spacing: 18) {
                    Image(systemName: "app.dashed").font(.system(size: 54, weight: .light))
                        .frame(width: 104, height: 104).background(.quaternary, in: RoundedRectangle(cornerRadius: 22))
                    VStack(alignment: .leading, spacing: 7) {
                        Text(package.name).font(.largeTitle.bold())
                        Text(package.description).font(.title3).foregroundStyle(.secondary)
                        Text("\(package.category)  ·  Version \(package.version)")
                            .font(.subheadline).foregroundStyle(.tertiary)
                    }
                }
                Divider()
                GroupBox("Application details") {
                    Grid(alignment: .leading, horizontalSpacing: 18, verticalSpacing: 12) {
                        detailRow("Publisher", package.publisher)
                        detailRow("Package format", package.kind.uppercased())
                        detailRow("Package size", ByteCountFormatter.string(fromByteCount: Int64(package.size), countStyle: .file))
                        detailRow("SHA-256", package.sha256, mono: true)
                    }.frame(maxWidth: .infinity, alignment: .leading).padding(.vertical, 6)
                }
                GroupBox("Verification") {
                    Label("Downloads use HTTPS", systemImage: "lock.shield").foregroundStyle(.secondary)
                    Label("Exact byte size checked", systemImage: "checkmark.seal").foregroundStyle(.secondary)
                    Label("SHA-256 verified before saving", systemImage: "checkmark.seal.fill").foregroundStyle(.secondary)
                    Label("BITE header and 16 KiB arena checked", systemImage: "cpu").foregroundStyle(.secondary)
                }
                HStack {
                    Button(action: onDownload) {
                        if isDownloading { ProgressView().controlSize(.small); Text("Verifying…") }
                        else { Label("Download verified package", systemImage: "arrow.down.circle.fill") }
                    }
                    .buttonStyle(.borderedProminent).disabled(isDownloading)
                    if let downloadLocation {
                        Button("Show in Finder") {
                            NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: downloadLocation)])
                        }
                    }
                    Spacer()
                    Link("Source", destination: package.source)
                }
                if let downloadLocation {
                    Label("Saved: \(downloadLocation)", systemImage: "checkmark.circle.fill")
                        .font(.caption).foregroundStyle(.green).textSelection(.enabled)
                }
                Text("Packages are downloaded to ~/Downloads/Satchel Depot. This version does not install software onto a connected PicoCalc or modify its SD card.")
                    .font(.footnote).foregroundStyle(.secondary)
            }
            .padding(28).frame(maxWidth: 760, alignment: .leading)
        }
    }

    private func detailRow(_ title: String, _ value: String, mono: Bool = false) -> some View {
        GridRow {
            Text(title).foregroundStyle(.secondary)
            Text(value).font(mono ? .system(.caption, design: .monospaced) : .body)
                .textSelection(.enabled).lineLimit(mono ? 2 : 1)
        }
    }
}

private struct EmptyStoreDetail: View {
    var body: some View {
        VStack(spacing: 14) {
            Image(systemName: "shippingbox").font(.system(size: 52)).foregroundStyle(.secondary)
            Text("Welcome to Satchel Store").font(.title2.bold())
            Text("Choose an application to view its details and download a verified package.")
                .foregroundStyle(.secondary).multilineTextAlignment(.center).frame(maxWidth: 360)
        }.frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}

private struct DeveloperToolsView: View {
    @State private var repositoryPath = UserDefaults.standard.string(forKey: "satchelRepositoryPath") ?? ""
    @State private var sourcePath = ""
    @State private var appName = "MyApp"
    @State private var output = "Choose your Satchel-for-PicoCalc checkout to enable SDK builds."
    @State private var isBuilding = false

    private var cliPath: URL? {
        let candidate = URL(fileURLWithPath: repositoryPath).appendingPathComponent("tools/satchel")
        return FileManager.default.isExecutableFile(atPath: candidate.path) ? candidate : nil
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack {
                VStack(alignment: .leading, spacing: 4) {
                    Text("Developer Tools").font(.largeTitle.bold())
                    Text("Build and inspect native Satchel BITE applications.").foregroundStyle(.secondary)
                }
                Spacer()
                Button("Done") { NSApp.keyWindow?.close() }.keyboardShortcut(.cancelAction)
            }
            GroupBox("Satchel repository") {
                HStack {
                    Text(repositoryPath.isEmpty ? "No repository selected" : repositoryPath)
                        .font(.caption.monospaced()).lineLimit(2).textSelection(.enabled)
                    Spacer()
                    Button("Choose…") { chooseRepository() }
                }.padding(4)
                if cliPath == nil {
                    Text("Select the root of a Satchel-for-PicoCalc checkout containing tools/satchel.")
                        .font(.caption).foregroundStyle(.orange)
                } else {
                    Label("SDK command-line tools found", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
                }
            }
            GroupBox("Build an application") {
                VStack(alignment: .leading, spacing: 12) {
                    TextField("Application name", text: $appName)
                    HStack {
                        Text(sourcePath.isEmpty ? "No C source selected" : sourcePath)
                            .font(.caption.monospaced()).lineLimit(1)
                        Spacer()
                        Button("Choose C source…") { chooseSource() }
                    }
                    HStack {
                        Button {
                            Task { await buildApplication() }
                        } label: {
                            if isBuilding { ProgressView().controlSize(.small); Text("Building…") }
                            else { Label("Build BITE package", systemImage: "hammer") }
                        }.disabled(cliPath == nil || sourcePath.isEmpty || appName.isEmpty || isBuilding)
                        Spacer()
                        Text("Builds to repository build/apps/").font(.caption).foregroundStyle(.secondary)
                    }
                }.padding(4)
            }
            GroupBox("SDK workflow") {
                Text("./tools/satchel new · build · inspect · validate · test")
                    .font(.system(.body, design: .monospaced)).textSelection(.enabled)
                Text("The SDK uses the repository's pinned ARM GNU toolchain and existing BITE packer. Store does not flash firmware, publish packages or change the approved Depot catalog.")
                    .font(.caption).foregroundStyle(.secondary).padding(.top, 4)
            }
            GroupBox("Build output") {
                ScrollView { Text(output).font(.system(.caption, design: .monospaced)).textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading).padding(6) }
                    .frame(minHeight: 100, maxHeight: 150)
            }
            Spacer(minLength: 0)
        }
        .padding(24)
    }

    private func chooseRepository() {
        let panel = NSOpenPanel(); panel.canChooseDirectories = true; panel.canChooseFiles = false; panel.allowsMultipleSelection = false
        if panel.runModal() == .OK, let url = panel.url {
            repositoryPath = url.path; UserDefaults.standard.set(url.path, forKey: "satchelRepositoryPath")
        }
    }

    private func chooseSource() {
        let panel = NSOpenPanel(); panel.canChooseDirectories = false; panel.canChooseFiles = true
        panel.allowedContentTypes = [.cSource]; panel.allowsMultipleSelection = false
        if panel.runModal() == .OK { sourcePath = panel.url?.path ?? "" }
    }

    @MainActor private func buildApplication() async {
        guard let cliPath else { return }
        isBuilding = true; output = "Starting Satchel SDK build…"
        let root = repositoryPath
        let name = appName
        let source = sourcePath
        let result = await Task.detached(priority: .userInitiated) { () -> String in
            let process = Process(); process.executableURL = URL(fileURLWithPath: "/bin/sh")
            process.arguments = [cliPath.path, "build", name, source]
            process.currentDirectoryURL = URL(fileURLWithPath: root)
            let pipe = Pipe(); process.standardOutput = pipe; process.standardError = pipe
            do {
                try process.run()
                let data = pipe.fileHandleForReading.readDataToEndOfFile()
                process.waitUntilExit()
                let text = String(decoding: data, as: UTF8.self)
                return "Exit code: \(process.terminationStatus)\n\(text)"
            } catch { return "Could not start SDK build: \(error.localizedDescription)" }
        }.value
        output = result; isBuilding = false
    }
}
