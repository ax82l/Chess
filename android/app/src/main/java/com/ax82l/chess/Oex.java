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
