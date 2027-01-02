fn main() {
    let obj = std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("thermal.obj");
    assert!(std::process::Command::new("cl.exe")
        .args(["/nologo", "/c", "/O1", "/Zl", "/GR-", "thermal.cpp"])
        .arg(format!("/Fo{}", obj.display()))
        .status()
        .unwrap()
        .success());
    println!("cargo:rerun-if-changed=thermal.cpp");
    println!("cargo:rustc-link-arg={}", obj.display());
    println!("cargo:rustc-link-lib=libcmt");
    let res = std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("pulse.res");
    assert!(std::process::Command::new("rc.exe")
        .args(["/nologo", "/fo"])
        .arg(&res)
        .arg("pulse.rc")
        .status()
        .unwrap()
        .success());
    println!("cargo:rerun-if-changed=pulse.ico");
    println!("cargo:rerun-if-changed=pulse.rc");
    println!("cargo:rustc-link-arg={}", res.display());
    println!("cargo:rustc-link-arg=/ENTRY:start");
    println!("cargo:rustc-link-lib=libvcruntime");
    println!("cargo:rustc-link-lib=ucrt");
}
