// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.app.Application

/** The app. It opens the files one time for all screens. */
class SolidVncApplication : Application() {
    /** The files of the app. The first use can throw a [NativeError]. */
    val data by lazy { AppData(filesDir.path) }
}
