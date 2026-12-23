use std::path::PathBuf;

fn main() {
    let manifest_dir = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir
        .parent()
        .expect("src-tauri parent")
        .parent()
        .expect("tauri-app parent");

    let ds_files = [
        "ds/hash_table.c",
        "ds/adj_list.c",
        "ds/queue.c",
        "ds/dsu.c",
        "ds/binary_heap.c",
    ];
    let core_files = [
        "core/social_api.c",
        "core/social_store.c",
        "core/csv_io.c",
        "core/graph_query.c",
        "core/recommend.c",
    ];

    for rel in ds_files.iter().chain(core_files.iter()) {
        println!("cargo:rerun-if-changed={}", repo_root.join(rel).display());
    }
    println!(
        "cargo:rerun-if-changed={}",
        repo_root.join("include/social_api.h").display()
    );
    println!(
        "cargo:rerun-if-changed={}",
        repo_root.join("core/social_internal.h").display()
    );
    println!(
        "cargo:rerun-if-changed={}",
        repo_root.join("app/bench_runner.h").display()
    );
    println!(
        "cargo:rerun-if-changed={}",
        repo_root.join("app/bench_runner.c").display()
    );
    println!(
        "cargo:rerun-if-changed={}",
        manifest_dir.join("abi_probe.c").display()
    );

    // 1) Compile L1 ds_lib (pure C11)
    let mut ds_build = cc::Build::new();
    ds_build.include(repo_root.join("ds"));
    for rel in &ds_files {
        ds_build.file(repo_root.join(rel));
    }
    configure_c11(&mut ds_build);
    ds_build.compile("ds_lib");

    // 2) Compile L2 social_core (pure C11)
    let mut core_build = cc::Build::new();
    core_build
        .include(repo_root.join("include"))
        .include(repo_root.join("core"))
        .include(repo_root.join("ds"));
    for rel in &core_files {
        core_build.file(repo_root.join(rel));
    }
    configure_c11(&mut core_build);
    core_build.compile("social_core");

    // 3) Compile shared benchmark runner + C11 ABI layout probe
    let mut bench_build = cc::Build::new();
    bench_build
        .include(repo_root.join("include"))
        .include(repo_root.join("app"))
        .file(repo_root.join("app/bench_runner.c"))
        .file(manifest_dir.join("abi_probe.c"));
    configure_c11(&mut bench_build);
    bench_build.compile("social_bench_runner");

    // Expose default data directory for dev builds
    let data_dir = repo_root.join("data");
    println!(
        "cargo:rustc-env=SOCIAL_DEV_DATA_DIR={}",
        data_dir.display()
    );

    tauri_build::build();
}

fn configure_c11(build: &mut cc::Build) {
    let target_env = std::env::var("CARGO_CFG_TARGET_ENV").unwrap_or_default();
    if target_env == "msvc" {
        build
            .flag("/std:c11")
            .flag("/utf-8")
            .define("_CRT_SECURE_NO_WARNINGS", None);
    } else {
        build.flag("-std=c11").flag("-Wall").flag("-Wextra");
    }
}
