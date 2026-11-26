package cn.trah.pingkk;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.ProxyInfo;
import android.net.RouteInfo;
import android.net.Uri;
import java.net.Inet4Address;
import java.net.InetAddress;

public final class NetworkInfo {
    private NetworkInfo() {}

    public static boolean copyReport(Context context, String uri) {
        try {
            ClipboardManager clipboard = context.getSystemService(ClipboardManager.class);
            clipboard.setPrimaryClip(ClipData.newUri(context.getContentResolver(), "pingkk", Uri.parse(uri)));
            return true;
        } catch (SecurityException e) {
            return false;
        }
    }

    public static String[] snapshot(Context context) {
        String[] values = {"", "", "", ""};
        ConnectivityManager manager = context.getSystemService(ConnectivityManager.class);
        LinkProperties link = manager.getLinkProperties(manager.getActiveNetwork());
        if (link == null) return values;
        StringBuilder dns = new StringBuilder();
        for (InetAddress address : link.getDnsServers()) {
            dns.append(address.getHostAddress()).append(' ');
        }
        values[0] = dns.toString();
        for (RouteInfo route : link.getRoutes()) {
            InetAddress gateway = route.getGateway();
            if (route.isDefaultRoute() && gateway != null && !gateway.isAnyLocalAddress())
                values[gateway instanceof Inet4Address ? 1 : 2] = gateway.getHostAddress();
        }
        ProxyInfo proxy = manager.getDefaultProxy();
        if (proxy != null) {
            if (!Uri.EMPTY.equals(proxy.getPacFileUrl())) values[3] = "PAC";
            else if (proxy.getHost() != null) values[3] = proxy.getHost() + ":" + proxy.getPort();
        }
        return values;
    }
}
