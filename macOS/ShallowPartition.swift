import ServiceManagement
import SwiftUI

@main
struct ShallowPartition: App {
    private let cleaner = SMAppService.agent(plistName: "local.shallow-partition.cleaner.plist")
    @Environment(\.scenePhase) private var phase
    @State private var status: SMAppService.Status = .notRegistered
    @State private var errorMessage: String?

    var body: some Scene {
        Window("Shallow Partition", id: "main") {
            VStack(alignment: .leading, spacing: 16) {
                Text("Shallow Partition").font(.title.bold())
                Text("Automatically removes AppleDouble (._) files from writable external exFAT drives.")
                    .foregroundStyle(.secondary)
                Text(statusText).fontWeight(.medium)
                HStack {
                    Button(status == .enabled ? "Stop Cleaning" : "Start Cleaning") {
                        do {
                            if status == .enabled {
                                try cleaner.unregister()
                            } else {
                                try cleaner.register()
                            }
                            errorMessage = nil
                        } catch {
                            errorMessage = error.localizedDescription
                        }
                        status = cleaner.status
                    }
                    .buttonStyle(.borderedProminent)
                    .disabled(status == .requiresApproval)
                    if status == .requiresApproval {
                        Button("Open Login Items") { SMAppService.openSystemSettingsLoginItems() }
                    }
                }
                if let errorMessage {
                    Text(errorMessage).foregroundStyle(.red)
                }
            }
            .padding(24)
            .frame(width: 400)
            .onAppear { status = cleaner.status }
            .onChange(of: phase) { _ in status = cleaner.status }
        }
        .windowResizability(.contentSize)
    }

    private var statusText: String {
        switch status {
        case .enabled: return "Automatic cleaning enabled"
        case .requiresApproval: return "Allow background activity in System Settings."
        default: return "Automatic cleaning stopped"
        }
    }
}
