# The C++ code finds these by name.
-keepclasseswithmembernames class org.solidvnc.app.Native { native <methods>; }
-keep interface org.solidvnc.app.NativeCallbacks { *; }
-keep class org.solidvnc.app.NativeError { <init>(byte[]); }
