# C++ resolves native symbols and these callbacks by their exact class/method names.
# Other Activity members remain eligible for shrinking, obfuscation and optimization.
-keep,allowoptimization class com.libnas.irca.MainActivity {
    native <methods>;
    public void updateUI();
    public void onCaptureResult(java.lang.String,java.lang.String,boolean,java.lang.String);
}
