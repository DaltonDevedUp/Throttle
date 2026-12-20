import SwiftUI
import UniformTypeIdentifiers

@main
struct ThrottleDesktop: App {
    var body: some Scene {
        Window("Throttle", id: "main") {
            Dashboard().preferredColorScheme(.dark)
        }.windowResizability(.contentSize).windowStyle(.hiddenTitleBar)
    }
}

struct Dashboard: View {
    private let root = Bundle.main.bundleURL.deletingLastPathComponent()
    @State private var metal = false
    @State private var status = "Ready"
    @State private var metrics: [String] = []
    @State private var cache = true
    @State private var busy = false
    @State private var error = false
    @State private var profile = "desktop"
    @State private var selected: URL?
    private let accent = Color(red: 0.39, green: 0.95, blue: 0.79)

    private struct Sample: Decodable {
        let shader_setup_ms: Double
        let intervals_ms: [Double]
        let image: String
    }

    private func readMetrics(_ log: URL) -> [String] {
        guard let raw = try? String(contentsOf: log, encoding: .utf8),
              let line = raw.split(separator: "\n").last(where: { $0.hasPrefix("{") }),
              let sample = try? JSONDecoder().decode(Sample.self, from: Data(line.utf8)),
              sample.intervals_ms.count == 360 else { return [] }
        let ms = sample.intervals_ms.sorted()
        let fps = 1000 * Double(ms.count) / ms.reduce(0,+)
        return [String(format:"%.1f",fps),String(format:"%.2f ms",ms[356]),
                String(format:"%.2f ms",sample.shader_setup_ms)]
    }

    func launch(_ name: String, _ args: [String]) {
        guard !busy else { return }
        let p = Process()
        p.executableURL = root.appendingPathComponent("throttle")
        p.arguments = args
        p.currentDirectoryURL = root
        let log = root.appendingPathComponent(".runtime/desktop.log")
        do {
            try Data().write(to: log, options: .atomic)
            let file = try FileHandle(forWritingTo: log)
            defer { try? file.close() }
            p.standardOutput = file
            p.standardError = file
            p.terminationHandler = { process in
                let code = process.terminationStatus
                DispatchQueue.main.async {
                    if args.first == "stress" && code == 0 {
                        metrics = readMetrics(log)
                    }
                    busy = false
                    error = code != 0
                    status = code == 0 ? "\(name) closed" : "\(name) exited with code \(code). Check the log."
                }
            }
            try p.run()
            busy = true
            error = false
            if args.first == "stress" { metrics = [] }
            status = "Running \(name)"
        } catch let issue {
            status = issue.localizedDescription
            error = true
        }
    }

    func browse() {
        let sheet = NSOpenPanel()
        sheet.allowedContentTypes = [UTType(filenameExtension:"exe") ?? .data]
        sheet.canChooseDirectories = false
        sheet.message = "Choose a trusted Windows executable. Programs can access your Mac files."
        if sheet.runModal() == .OK { selected = sheet.url }
    }

    var body: some View {
        VStack(alignment:.leading,spacing:20) {
            HStack {
                Image(systemName:"speedometer").font(.system(size:30)).foregroundStyle(accent)
                Text("Throttle").font(.system(size:28,weight:.bold,design:.rounded))
                Spacer()
                Text("0.5   /   APPLE SILICON").font(.caption.monospaced()).foregroundStyle(.secondary)
            }
            VStack(alignment:.leading,spacing:14) {
                Label("Freedoom   ·   Phase 2",systemImage:"gamecontroller.fill")
                    .font(.title2.bold())
                Text("Windows x64     /     960 × 720     /     Windowed").foregroundStyle(.secondary)
                HStack(spacing:18) {
                    Picker("Graphics",selection:$metal) {
                        Text("Direct3D 9").tag(false)
                        Text("Direct3D 11 · Metal").tag(true)
                    }.pickerStyle(.segmented).labelsHidden()
                    Button("Play") {
                        launch("Freedoom",metal ? ["play","freedoom","dx11"] : ["play","freedoom"])
                    }.controlSize(.large).buttonStyle(.borderedProminent).tint(accent).foregroundStyle(.black)
                }
            }.padding(22).background(LinearGradient(colors:[Color(red:0.07,green:0.24,blue:0.24),Color(red:0.10,green:0.14,blue:0.20)],startPoint:.topLeading,endPoint:.bottomTrailing),in:RoundedRectangle(cornerRadius:16))
            .disabled(busy)
            VStack(alignment:.leading,spacing:12) {
                Text("Windows application").font(.headline)
                HStack {
                    Button("Choose .exe…",action:browse)
                    Text(selected?.lastPathComponent ?? "No file selected").foregroundStyle(.secondary)
                        .lineLimit(1).truncationMode(.middle)
                    Spacer()
                    Button("Run") {
                        if let url=selected { launch(url.lastPathComponent,["run",profile,url.path]) }
                    }.disabled(selected==nil || profile.range(of:#"\A[A-Za-z0-9_-]{1,48}\z"#,options:.regularExpression)==nil)
                }
                HStack {
                    Text("Profile")
                    TextField("Profile name",text:$profile).textFieldStyle(.roundedBorder).frame(width:155)
                    Text("Reuse a profile to keep saves and settings.").font(.caption).foregroundStyle(.secondary)
                }
            }.padding(.horizontal,4).disabled(busy)
            VStack(alignment:.leading,spacing:12) {
                HStack {
                    Text("1080p stress test").font(.headline)
                    Spacer()
                    Toggle("Shader cache",isOn:$cache).toggleStyle(.switch).controlSize(.small)
                    Button("Benchmark") { launch("Benchmark",["stress",cache ? "on" : "off"]) }
                }
                HStack(spacing:0) {
                    ForEach(0..<3,id: \.self) { i in
                        VStack(alignment:.leading,spacing:4) {
                            Text(["Present calls / s","P99 interval","Shader setup"][i])
                                .font(.caption).foregroundStyle(.secondary)
                            Text(metrics.isEmpty ? "—" : metrics[i])
                                .font(.system(size:19,weight:.medium,design:.rounded))
                                .monospacedDigit().foregroundStyle(accent)
                        }.frame(maxWidth:.infinity,alignment:.leading)
                    }
                }
            }.padding(16).background(Color.white.opacity(0.045),in:RoundedRectangle(cornerRadius:12))
            .disabled(busy)
            Divider()
            HStack {
                Circle().fill(error ? Color.orange : accent).frame(width:7,height:7)
                Text(status).font(.callout).lineLimit(2)
                Spacer()
                Button("Run 3D demo") { launch("Demo",["demo"]) }.disabled(busy)
                Button("Show log") {
                    let url=root.appendingPathComponent(".runtime/desktop.log")
                    NSWorkspace.shared.activateFileViewerSelecting([url])
                }.disabled(!FileManager.default.fileExists(atPath:root.appendingPathComponent(".runtime/desktop.log").path))
            }
        }.padding(28).frame(width:580).background(Color(red:0.065,green:0.08,blue:0.105))
    }
}
