// The interface made with the VSCP Works UI designer, in a WKWebView. Its
// files (the www folder next to the ios folder) are in the app and are
// loaded from there, so the app works without a web server. The VSCP
// server to connect to is set in the app (at the first start, or from the
// interface) or in the iOS Settings app.

import UIKit
import WebKit

final class WebViewController: UIViewController, WKNavigationDelegate, WKScriptMessageHandler {

    private var webView: WKWebView!
    private var settingsShown = false

    private static let serverKey = "server"
    private static let keepScreenOnKey = "keepScreenOn"

    override func viewDidLoad() {
        super.viewDidLoad()
        let info = Bundle.main.infoDictionary ?? [:]
        UserDefaults.standard.register(defaults: [
            Self.serverKey: info["VSCPUIDefaultServer"] as? String ?? "",
            Self.keepScreenOnKey: info["VSCPUIKeepScreenOn"] as? Bool ?? true,
        ])

        let config = WKWebViewConfiguration()
        config.userContentController.add(self, name: "vscpApp")
        config.allowsInlineMediaPlayback = true
        config.mediaTypesRequiringUserActionForPlayback = []

        webView = WKWebView(frame: .zero, configuration: config)
        webView.navigationDelegate = self
        webView.allowsBackForwardNavigationGestures = true
        webView.translatesAutoresizingMaskIntoConstraints = false
        webView.isOpaque = false
        view.backgroundColor = .systemBackground
        webView.backgroundColor = .systemBackground
        view.addSubview(webView)
        NSLayoutConstraint.activate([
            webView.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor),
            webView.bottomAnchor.constraint(equalTo: view.safeAreaLayoutGuide.bottomAnchor),
            webView.leadingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.leadingAnchor),
            webView.trailingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.trailingAnchor),
        ])

        NotificationCenter.default.addObserver(self, selector: #selector(settingsChanged),
                                               name: UserDefaults.didChangeNotification, object: nil)
        loadInterface()
    }

    override func viewDidAppear(_ animated: Bool) {
        super.viewDidAppear(animated)
        let needsServer = Bundle.main.infoDictionary?["VSCPUINeedsServer"] as? Bool ?? false
        if needsServer && host.isEmpty && !settingsShown {
            showSettings()
        }
    }

    // MARK: Settings

    private var host: String {
        (UserDefaults.standard.string(forKey: Self.serverKey) ?? "").trimmingCharacters(in: .whitespaces)
    }

    private var loadedHost = ""

    private func loadInterface() {
        loadedHost = host
        UIApplication.shared.isIdleTimerDisabled = UserDefaults.standard.bool(forKey: Self.keepScreenOnKey)

        // What the interface can ask the app: window.VscpAppNative
        let hostJson = (try? String(data: JSONEncoder().encode([loadedHost]), encoding: .utf8)) ?? "[\"\"]"
        let bridge = """
            window.VscpAppNative = {
              host: function () { return \(hostJson)[0]; },
              platform: function () { return 'ios'; },
              openSettings: function () { window.webkit.messageHandlers.vscpApp.postMessage('settings'); }
            };
            """
        let ucc = webView.configuration.userContentController
        ucc.removeAllUserScripts()
        ucc.addUserScript(WKUserScript(source: bridge, injectionTime: .atDocumentStart, forMainFrameOnly: true))

        guard let www = Bundle.main.url(forResource: "www", withExtension: nil) else {
            return
        }
        webView.loadFileURL(www.appendingPathComponent("index.html"), allowingReadAccessTo: www)
    }

    @objc private func settingsChanged() {
        DispatchQueue.main.async {
            UIApplication.shared.isIdleTimerDisabled = UserDefaults.standard.bool(forKey: Self.keepScreenOnKey)
            if self.host != self.loadedHost {
                // The connections are made again, to the new server
                self.loadInterface()
            }
        }
    }

    private func showSettings() {
        guard presentedViewController == nil else {
            return
        }
        settingsShown = true
        let alert = UIAlertController(
            title: NSLocalizedString("Settings", comment: ""),
            message: NSLocalizedString("The VSCP server: its name or address on the network.", comment: ""),
            preferredStyle: .alert)
        alert.addTextField { field in
            field.text = self.host
            field.placeholder = "192.168.1.10 or vscp.local"
            field.keyboardType = .URL
            field.autocapitalizationType = .none
            field.autocorrectionType = .no
            field.clearButtonMode = .whileEditing
        }
        alert.addAction(UIAlertAction(title: NSLocalizedString("Cancel", comment: ""), style: .cancel))
        alert.addAction(UIAlertAction(title: NSLocalizedString("Save", comment: ""), style: .default) { _ in
            let h = (alert.textFields?.first?.text ?? "").trimmingCharacters(in: .whitespaces)
            if !h.isEmpty && h.range(of: "^(\\[[0-9A-Fa-f:.]+\\]|[A-Za-z0-9.-]+)$", options: .regularExpression) == nil {
                let bad = UIAlertController(
                    title: NSLocalizedString("Not a server", comment: ""),
                    message: NSLocalizedString("Give a name or an address, without ws:// and without a port.", comment: ""),
                    preferredStyle: .alert)
                bad.addAction(UIAlertAction(title: "OK", style: .default) { _ in self.showSettings() })
                self.present(bad, animated: true)
                return
            }
            UserDefaults.standard.set(h, forKey: Self.serverKey)
        })
        present(alert, animated: true)
    }

    // MARK: WKScriptMessageHandler

    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        if (message.body as? String) == "settings" {
            showSettings()
        }
    }

    // MARK: WKNavigationDelegate

    func webView(_ webView: WKWebView, decidePolicyFor navigationAction: WKNavigationAction,
                 decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        // Links out of the interface open in Safari
        if let url = navigationAction.request.url, !url.isFileURL, navigationAction.navigationType == .linkActivated {
            UIApplication.shared.open(url)
            decisionHandler(.cancel)
            return
        }
        decisionHandler(.allow)
    }
}
