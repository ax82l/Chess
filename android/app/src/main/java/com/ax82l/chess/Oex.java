// Oex.java
/*

* Chess — Terminal Chess Platform
* Copyright (C) 2026 ax82l
* 
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
* 
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
* 
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <https://www.gnu.org/licenses/>.
  */
package com.ax82l.chess;
import android.content.Context;
import android.content.Intent;
import android.content.pm.*;
import android.content.res.*;
import org.xmlpull.v1.XmlPullParser;
import java.io.File;
import java.util.*;
final class Oex {
    static Map<String, String> find(Context c) {
        Map<String, String> engines = new LinkedHashMap<>();
        PackageManager pm = c.getPackageManager();
        for (ResolveInfo info : pm.queryIntentActivities(new Intent("intent.chess.provider.ENGINE"), PackageManager.GET_META_DATA)) {
            try {
                ApplicationInfo app = info.activityInfo.applicationInfo;
                Resources res = pm.getResourcesForApplication(app);
                XmlResourceParser x = res.getXml(res.getIdentifier("enginelist", "xml", app.packageName));
                for (int e = x.next(); e != XmlPullParser.END_DOCUMENT; e = x.next()) {
                    if (e != XmlPullParser.START_TAG || !x.getName().equals("engine")) continue;
                    String target = x.getAttributeValue(null, "target");
                    File file = new File(app.nativeLibraryDir, x.getAttributeValue(null, "filename"));
                    if (target != null && target.contains("arm64-v8a") && file.exists())
                        engines.put(x.getAttributeValue(null, "name"), file.getPath());
                }
            } catch (Exception ignored) { }
        }
        return engines;
    }
}
