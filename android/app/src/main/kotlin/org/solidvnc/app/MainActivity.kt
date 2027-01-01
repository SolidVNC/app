// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Color
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels

/** The only activity. It shows the list of computers or the connection. */
class MainActivity : ComponentActivity() {
    private val model: MainModel by viewModels()

    /** The computer that waits for the answer about the permission. */
    private var waiting: String? = null

    // Without the permission, a computer in the internet is still possible. Thus connect after each answer.
    private val permission = registerForActivityResult(ActivityResultContracts.RequestPermission()) {
        waiting?.let(::open)
        waiting = null
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // The top of the list is light in both themes.
        enableEdgeToEdge(SystemBarStyle.light(Color.TRANSPARENT, Color.TRANSPARENT))
        try {
            (application as SolidVncApplication).data
        } catch (error: NativeError) {
            setContent { SolidVncTheme { MessageDialog(error.message.orEmpty(), ::finish) } }
            return
        }
        if (savedInstanceState == null) useLink(intent)
        setContent {
            SolidVncTheme {
                val session = model.session
                if (session == null) HomeScreen(model, ::connect) else ViewerScreen(model, session, ::connect)
                MainDialogs(model, ::connect)
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        useLink(intent)
    }

    /** Show the question about the link that started the app. */
    private fun useLink(intent: Intent) {
        if (intent.action == Intent.ACTION_VIEW) intent.dataString?.let(model::openLink)
    }

    /**
     * Connect to a computer. Ask for the permission first, if it is necessary.
     * @param target  The name of a saved computer, or an address.
     */
    private fun connect(target: String) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.CINNAMON_BUN &&
            checkSelfPermission(Manifest.permission.ACCESS_LOCAL_NETWORK) != PackageManager.PERMISSION_GRANTED
        ) {
            waiting = target
            permission.launch(Manifest.permission.ACCESS_LOCAL_NETWORK)
        } else {
            open(target)
        }
    }

    /** Connect to a computer with the size of this screen. */
    private fun open(target: String) {
        val screen = resources.configuration
        model.connect(target, screen.screenWidthDp, screen.screenHeightDp)
    }
}
