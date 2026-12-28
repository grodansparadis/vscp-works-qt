// {{APP_NAME}}: an iOS app made with the VSCP Works UI designer

import SwiftUI

@main
struct VscpApp: App {
    var body: some Scene {
        WindowGroup {
            InterfaceView()
                .ignoresSafeArea(.keyboard)
        }
    }
}

/// The interface (a WKWebView) in SwiftUI
struct InterfaceView: UIViewControllerRepresentable {
    func makeUIViewController(context: Context) -> WebViewController {
        WebViewController()
    }

    func updateUIViewController(_ controller: WebViewController, context: Context) {}
}
