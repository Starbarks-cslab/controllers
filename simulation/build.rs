use std::{env, fs, path::PathBuf, process::Command};

fn main() {
    println!("cargo:rerun-if-changed=assets/starbarks-icon-compact.ico");
    winresource::WindowsResource::new()
        .set_icon("assets/starbarks-icon-compact.ico")
        .compile()
        .expect("Failed to embed the Starbarks executable icon");
    println!("cargo:rerun-if-env-changed=MUJOCO_DIR");
    println!("cargo:rerun-if-changed=src/native.c");
    let root = PathBuf::from(env::var_os("MUJOCO_DIR").expect("Set MUJOCO_DIR to the MuJoCo SDK"));
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let dll = [root.join("bin/mujoco.dll"), root.join("mujoco.dll")]
        .into_iter()
        .find(|p| p.is_file())
        .expect("Missing mujoco.dll");
    println!("cargo:rerun-if-changed={}", dll.display());
    // Cargo adds native link directories under target to PATH for run and test.
    fs::copy(&dll, out.join("mujoco.dll")).expect("Failed to stage mujoco.dll for Cargo");
    println!("cargo:rerun-if-changed={}", root.join("include").display());
    let mut build = cc::Build::new();
    build
        .include(root.join("include"))
        .file("src/native.c")
        .flag("/std:c11");
    let compiler = build.get_compiler();
    let tool = compiler.path().with_file_name("lib.exe");
    // The Windows Python wheel ships headers and DLL but not an import library.
    let exports = "mj_version mj_loadXML mj_makeData mj_deleteData mj_deleteModel mj_resetDataKeyframe mj_forward mj_step mj_ray mj_name2id mjv_defaultCamera mjv_moveCamera mjv_defaultOption mjv_defaultScene mjv_makeScene mjv_updateScene mjv_freeScene mjr_defaultContext mjr_makeContext mjr_freeContext mjr_setBuffer mjr_render mjr_readPixels mjr_getError";
    fs::write(
        out.join("mujoco.def"),
        format!(
            "LIBRARY mujoco.dll\nEXPORTS\n{}\n",
            exports.replace(' ', "\n")
        ),
    )
    .unwrap();
    assert!(
        Command::new(tool)
            .current_dir(&out)
            .args([
                "/nologo",
                "/def:mujoco.def",
                "/machine:x64",
                "/out:mujoco.lib"
            ])
            .status()
            .expect("MSVC lib.exe")
            .success()
    );
    build.compile("bench_native");
    for lib in ["mujoco", "opengl32", "user32", "gdi32"] {
        println!("cargo:rustc-link-lib={lib}");
    }
}
