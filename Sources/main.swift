import Foundation
import Darwin

func fail(_ reason: String, _ code: Int32 = 64) -> Never {
    FileHandle.standardError.write(Data(("Throttle: " + reason + "\n").utf8))
    exit(code)
}

let help = """
Throttle 0.5 • Windows x64 on Apple silicon
  throttle version
  throttle cpu
  throttle demo [lazy|prewarm]
  throttle gpu
  throttle stress [on|off]
  throttle play freedoom [dx11]
  throttle run PROFILE PROGRAM.exe [arguments ...]
Each profile has a persistent Windows drive. Only run trusted programs.
"""
var args = Array(CommandLine.arguments.dropFirst())
if args.isEmpty || args == ["--help"] { print(help); exit(0) }
let fm = FileManager.default
guard let root = Bundle.main.executableURL?.resolvingSymlinksInPath().deletingLastPathComponent()
else { fail("Cannot locate installation.") }
if args.first == "demo" {
    let mode = args.count == 2 ? args[1] : "lazy"
    guard args.count <= 2, ["lazy", "prewarm"].contains(mode) else { fail(help) }
    args = ["run", "verify", root.appendingPathComponent("bench/scene.exe").path, mode, "360"]
}
var cacheMode: String?
if args.first == "stress" {
    guard args.count == 1 || (args.count == 2 && ["on","off"].contains(args[1])) else { fail(help) }
    cacheMode = args.last == "off" ? "0" : "1"
    args = ["run", "verify", root.appendingPathComponent("bench/scene.exe").path, "lazy", "360", "stress"]
}
if args == ["gpu"] {
    args = ["run", "verify", root.appendingPathComponent("bench/scene.exe").path, "prewarm", "90", "gpu"]
}
if args == ["play","freedoom","dx11"] {
    args = ["run", "freedoom11", root.appendingPathComponent(".runtime/game11/chocolate-doom.exe").path]
}
if args == ["play", "freedoom"] {
    args = ["run", "freedoom", root.appendingPathComponent(".runtime/game/chocolate-doom.exe").path]
}

struct GameProfile: Decodable {
    enum Renderer: String, Decodable { case direct3d, direct3d11, opengl, software }
    let executable: String
    let sdlRenderer: Renderer?
    let shaderCache: Bool?
    let arguments: [String]
}

let wine = root.appendingPathComponent(".runtime/Wine Stable.app/Contents/Resources/wine/bin/wine")
let task = Process()
task.executableURL = wine
var env = ProcessInfo.processInfo.environment.filter {
    !$0.key.hasPrefix("WINE") && !$0.key.hasPrefix("CX_")
}
env["MVK_CONFIG_LOG_LEVEL"] = "1"
env["WINEDEBUG"] = env["THROTTLE_DEBUG"] ?? "-all"
env["WINEDLLOVERRIDES"] = "winemenubuilder.exe=d"
if args == ["cpu"] {
    let helper = root.appendingPathComponent("throttle-cpu")
    guard fm.isExecutableFile(atPath: helper.path) else { fail("Build the CPU prototype with make cpu.",69) }
    task.executableURL = helper
    task.arguments = []
} else if args == ["version"] {
    print("Throttle 0.5 / DXMT 0.81")
    fflush(stdout)
    task.arguments = ["--version"]
} else {
    guard args.count >= 3, args[0] == "run" else { fail(help) }
    guard args[1].range(of: #"\A[a-zA-Z0-9_-]{1,48}\z"#, options: .regularExpression) != nil
    else { fail("Use 1–48 letters, digits, underscores or hyphens for the profile.") }
    let program = URL(fileURLWithPath: args[2]).standardizedFileURL
    guard program.pathExtension.lowercased() == "exe",
          (try? program.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true,
          fm.isReadableFile(atPath: program.path) else { fail("Expected a readable .exe file.", 66) }
    let base = root.appendingPathComponent(".prefixes")
    // The two renderers use the same game prefix, so switching costs no extra Wine install.
    let prefix = base.appendingPathComponent(args[1] == "freedoom11" ? "freedoom" : args[1])
    do {
        try fm.createDirectory(at: base, withIntermediateDirectories: true)
        guard prefix.resolvingSymlinksInPath().path == prefix.path else { fail("Unexpected profile symlink.") }
    } catch { fail(error.localizedDescription, 73) }
    env["WINEPREFIX"] = prefix.path
    task.currentDirectoryURL = program.deletingLastPathComponent()
    var defaults: [String] = []
    let profile = root.appendingPathComponent("profiles").appendingPathComponent(args[1] + ".json")
    if fm.fileExists(atPath: profile.path) {
        do {
            let config = try JSONDecoder().decode(GameProfile.self, from: Data(contentsOf: profile))
            if config.executable.lowercased() == program.lastPathComponent.lowercased() {
                defaults = config.arguments
                if let enabled = config.shaderCache, cacheMode == nil {
                    cacheMode = enabled ? "1" : "0"
                }
                if let renderer = config.sdlRenderer {
                    env["SDL_RENDER_DRIVER"] = renderer.rawValue
                }
                FileHandle.standardError.write(Data("Throttle profile: \(args[1])\n".utf8))
            }
        } catch { fail("Invalid profile \(profile.lastPathComponent): \(error)", 65) }
    }
    task.arguments = [program.path] + defaults + Array(args.dropFirst(3))
}
guard let binary = task.executableURL, fm.isExecutableFile(atPath: binary.path) else { fail("Run make setup first.", 69) }
if let cacheMode { env["THROTTLE_HLSL_CACHE"] = cacheMode }
task.environment = env
do { try task.run() } catch { fail(error.localizedDescription, 70) }
task.waitUntilExit()
exit(task.terminationStatus + (task.terminationReason == .uncaughtSignal ? 128 : 0))
