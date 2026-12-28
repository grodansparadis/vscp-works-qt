// {{APP_NAME}}: the interface made with the VSCP Works UI designer, in the
// system WebView. The interface's files (the www folder next to the android
// folder) are the app's assets and are served to the WebView as
// http://appassets.androidplatform.net/assets/, so
// the app works without a web server. The VSCP server to connect to is set
// in the app's settings.

package {{APP_ID}}

import android.app.Activity
import android.app.AlertDialog
import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.text.InputType
import android.view.WindowInsets
import android.view.WindowManager
import android.webkit.JavascriptInterface
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.CheckBox
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import androidx.webkit.WebViewAssetLoader

class MainActivity : Activity() {

    private lateinit var webView: WebView
    private val prefs by lazy { getSharedPreferences("settings", Context.MODE_PRIVATE) }
    private val startUrl = "http://" + WebViewAssetLoader.DEFAULT_DOMAIN + "/assets/index.html"
    private var settingsOpen = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        webView = WebView(this)
        setContentView(webView)

        // Android 15 draws apps under the system bars: keep the interface clear of them
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            webView.setOnApplyWindowInsetsListener { v, insets ->
                val bars = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
                v.setPadding(bars.left, bars.top, bars.right, bars.bottom)
                insets
            }
        }

        val loader = WebViewAssetLoader.Builder()
            .setHttpAllowed(true)
            .addPathHandler("/assets/", WebViewAssetLoader.AssetsPathHandler(this))
            .build()

        webView.webViewClient = object : WebViewClient() {
            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? =
                loader.shouldInterceptRequest(request.url)

            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                // Links out of the interface open in the browser
                if (request.url.host == WebViewAssetLoader.DEFAULT_DOMAIN) {
                    return false
                }
                try {
                    startActivity(Intent(Intent.ACTION_VIEW, request.url))
                } catch (e: ActivityNotFoundException) {
                    Toast.makeText(this@MainActivity, request.url.toString(), Toast.LENGTH_LONG).show()
                }
                return true
            }
        }
        webView.settings.javaScriptEnabled = true
        webView.settings.domStorageEnabled = true
        webView.settings.mediaPlaybackRequiresUserGesture = false
        webView.addJavascriptInterface(Native(), "VscpAppNative")

        applyKeepScreenOn()
        if (savedInstanceState == null || webView.restoreState(savedInstanceState) == null) {
            webView.loadUrl(startUrl)
        }

        if (isSettingsIntent(intent) || (resources.getBoolean(R.bool.needs_server) && host().isEmpty())) {
            showSettings()
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        if (isSettingsIntent(intent)) {
            showSettings()
        }
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        webView.saveState(outState)
    }

    @Deprecated("The back key on older Android")
    override fun onBackPressed() {
        if (webView.canGoBack()) {
            webView.goBack()
        } else {
            @Suppress("DEPRECATION")
            super.onBackPressed()
        }
    }

    private fun isSettingsIntent(i: Intent?) = i?.action == "$packageName.SETTINGS"

    /** The VSCP server (a host name or an address), from the settings */
    private fun host(): String =
        (prefs.getString("server", null) ?: getString(R.string.default_server)).trim()

    private fun keepScreenOn(): Boolean =
        prefs.getBoolean("keep_screen_on", resources.getBoolean(R.bool.keep_screen_on))

    private fun applyKeepScreenOn() {
        if (keepScreenOn()) {
            window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        } else {
            window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        }
    }

    private fun showSettings() {
        if (settingsOpen) {
            return
        }
        settingsOpen = true
        val pad = (16 * resources.displayMetrics.density).toInt()
        val box = LinearLayout(this)
        box.orientation = LinearLayout.VERTICAL
        box.setPadding(pad, pad / 2, pad, 0)

        val label = TextView(this)
        label.text = getString(R.string.server_label)
        box.addView(label)

        val server = EditText(this)
        server.inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
        server.hint = getString(R.string.server_hint)
        server.setText(host())
        server.setSingleLine()
        box.addView(server)

        val keep = CheckBox(this)
        keep.text = getString(R.string.keep_screen_on)
        keep.isChecked = keepScreenOn()
        box.addView(keep)

        val dialog = AlertDialog.Builder(this)
            .setTitle(R.string.settings)
            .setView(box)
            .setPositiveButton(android.R.string.ok, null)
            .setNegativeButton(android.R.string.cancel, null)
            .setOnDismissListener { settingsOpen = false }
            .create()
        dialog.setOnShowListener {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
                val h = server.text.toString().trim()
                if (h.isNotEmpty() && !HOST.matches(h)) {
                    server.error = getString(R.string.server_error)
                    return@setOnClickListener
                }
                val changed = h != host()
                prefs.edit().putString("server", h).putBoolean("keep_screen_on", keep.isChecked).apply()
                applyKeepScreenOn()
                dialog.dismiss()
                if (changed) {
                    // The connections are made again, to the new server
                    webView.loadUrl(startUrl)
                }
            }
        }
        dialog.show()
    }

    /** What the interface can ask the app (window.VscpAppNative) */
    inner class Native {
        @JavascriptInterface
        fun host(): String = this@MainActivity.host()

        @JavascriptInterface
        fun platform(): String = "android"

        @JavascriptInterface
        fun openSettings() {
            runOnUiThread { showSettings() }
        }
    }

    companion object {
        /** A host name, an IPv4 address or an [IPv6] address, without a port */
        private val HOST = Regex("^(\\[[0-9A-Fa-f:.]+\\]|[A-Za-z0-9.-]+)$")
    }
}
