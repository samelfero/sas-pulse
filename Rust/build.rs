fn main() {
    let res = std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("pulse.res");
    assert!(std::process::Command::new("rc.exe")
        .args(["/nologo", "/fo"]).arg(&res).arg("pulse.rc").status().unwrap().success());
    println!("cargo:rerun-if-changed=pulse.ico");
    println!("cargo:rerun-if-changed=pulse.rc");
    println!("cargo:rustc-link-arg={}", res.display());
    println!("cargo:rustc-link-arg=/ENTRY:start");
    println!("cargo:rustc-link-lib=libvcruntime");
    println!("cargo:rustc-link-lib=ucrt");
}

