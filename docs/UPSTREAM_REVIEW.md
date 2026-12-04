# Upstream review (google/mozc, 2026-12-04)

Upstream commits not yet in marinaMoji. Sorted from commit messages and file overlap, with targeted checks of the "Ask you" areas. Not every diff has been read. Edit the groups as you see fit.

## Agreed in principle, with conditions (12)

Decided 2026-12-04. Each needs the stated work first.

### Windows language bar removal. We have our own toolbar. Upstream keeps the taskbar mode button; our edits to the removed legacy buttons go with them. Needs a Windows test of the mode icon, its menu and hiding it. Tracked in #180.

- `6a4cd6294` Remove legacy LangBar support in Windows (#1599)
- `66ebd06df` Remove legacy images used by the removed legacy LangBar.
- `8e9b62176` Fold TipLangBarToggleButton into TipLangBarButton (#1614)
- `ddb881ad5` Remove unused visibility specs (last referenced in codebase over 205 days ago)

### Windows text renderer. Needs Windows testing, including missing-font detection and the variant palette. Tracked in #179.

- `777853eba` Share a single `TextRenderer` among Win32 windows (#1615)
- `955b59193` Remove `GdiTextRenderer` (#1628)

### macOS installer. Ours is deliberately robust: show that the upstream version does everything ours does BEFORE removing any code.

- `18b49c558` Skip input source registration when already enabled or installed via CLI.
- `a24a99358` Add license agreement HTML for dev channel in macOS installer.
- `6c1e1d277` Remove legacy InstallerPane plugins (ActivatePane, DevConfirmPane) on macOS.

### Client library split. Means rewiring our additions; needs thorough smoke testing.

- `ff6867d1d` Move ServerLauncher to server_launcher.h and decouple ClientInterface.
- `4296ee6ca` Use ClientFactory::NewClient and ClientInterface in mac and emacs.
- `86086e39e` Extract ClientImpl to client_impl.h and keep only ClientFactory in client.h.

## Undecided (1)



### Upstream version number (3.35.6354). Does not affect our product version or update checks. It does set the engine version shown to users and the Windows MSI version number.

- `0136c3578` Update the version: 3.34.6345 → 3.35.6354

## Done (51)

Applied and pushed 2026-12-04. Tested locally on macOS; CI passed afterwards.

### Defensive: ignore engine reload commands on desktop.

- `b7c2163fb` Ignore engine reload commands on desktop platforms.

### Remove the unused suffix dictionary (only DataManager still refers to it here).

- `c522c26fe` [mozc] Replace suffix dictionary data in the data set with empty placeholders
- `bcec71580` [mozc] Stop loading suffix dictionary data in DataManager
- `7296840bb` Remove unused suffix.txt files and deploy references.
- `648efd377` Remove disable_zero_query_suffix_prediction proto field and flag.
- `92c7ecf48` Drop per-dataset pos_list.inc in favor of pos_cost_map.inc

### Small fixes: memory sharing, unused member, compiler warnings, temp file name.

- `ec8c69423` Share single thread_local Lattice in ImmutableConverter and ImmutableDecoder
- `245e3e51f` Remove unused `r_num_elements_` member from `Segmenter`
- `b0ed7e5d6` Fix `-Wunneeded-internal-declaration` in `base/init_mozc.cc`
- `314c04513` Fix trivial deprecated-declaration compiler warnings in OSS Mozc builds
- `26a0f5ee9` Fix non-deprecated compiler warnings in OSS Mozc builds
- `b94d23fde` Remove or annotate unused libc++ struct variables
- `183f4c761` Fix a harmless typo in the temp output file name (#1630)
- `1dbe6ad10` Remove <windows.h> include from base/file_util.h.

### Android-related platform checks, and NDK r30. Android package builds with r30; not run on a device.

- `802dbd1e8` Replace #if defined with if constexpr in immutable_converter and immutable_decoder
- `0ffa90050` Replace #ifdef __ANDROID__ with port::IsAndroid() in VariantsRewriter
- `29041048f` Replace #ifdef with if constexpr GTEST_SKIP() in unit tests
- `983aadf37` Replace #if defined(__ANDROID__) with if constexpr in ConfigHandler.
- `3b8c214cc` Replace #if defined(__ANDROID__) with if constexpr in ConfigHandlerTest.
- `685323281` Replace #ifdef with if constexpr in base unit tests.
- `af47681e0` Distinguish Linux desktop from non-application builds in mozc::port.
- `f3996ea22` Add IsChannelDev, IsGoogleOfficialBuild, and IsDebugBuild to mozc::port.
- `384f1b411` Replace #ifndef MOZC_APPLICATION_BUILD with port::IsApplicationBuild() in config_handler.
- `7843da458` Deduplicate LoudsTrie cache sizes in SystemDictionary with port::IsApplicationBuild().
- `f1470371f` Use port::IsApplicationBuild() for event count in session_handler_stress_test.
- `cbdf9b52d` Unify error message dialog launching in Process with port::IsLinux().
- `13c1ed91d` Replace MOZC_APPLICATION_BUILD macros with port predicates in Rewriter.
- `1840758fb` Replace MOZC_HAVE_MLOCK preprocessor macros with port predicates in Mmap.
- `fd2dc6d60` Replace #ifdef CHANNEL_DEV with port::IsChannelDev() in config_handler.
- `f687b9739` Remove unused Bazel configs, redundant prod branch, and unused defines.
- `517a127cb` Update Android NDK from r29 to r30 (#1570)

### Cleanup stage 1: platform checks and tests. 223 tests pass on macOS; CI passed.

- `31c3111e6` Replace #if defined with if constexpr in Client::LaunchTool
- `8ac1a4314` Replace #ifdef with if constexpr in ConfigHandlerTest.GetDefaultConfig
- `5e5495c6f` Replace #ifdef __APPLE__ with if constexpr in ClientTest
- `4ca23628b` Replace #ifdef with if constexpr in engine_output_test
- `a9d9d7055` Replace #if __APPLE__ with if constexpr in session_regression_test
- `7a09b288a` Replace #if defined(__APPLE__) with if constexpr in Client::ResetHistory.
- `d100dfb99` Replace #ifdef _WIN32 with port::IsWindows() in ipc_test.
- `cfa3dec89` Remove EXPECT_TRUE around void SetConfig calls in ConfigHandlerTest. (already covered by our test; not applied)
- `0d3edacf1` Clarify Windows timestamp resolution comment in UserDictionaryTest.

### Cleanup stage 2: C++20 modernisation. Hand-tested on macOS; Linux and Windows hand tests in #181.

- `ea787fe73` Modernize synchronization, attributes, and CoreFoundation RAII.
- `242f6f967` Replace mozc::strings::Assign with direct std::string assignment.
- `c655cefdb` Replace node-based maps with flat containers and .contains().
- `80c3d406d` Modernize callables, stringification, and string helpers.
- `c4dc76778` Migrate UTF-8 iteration to Utf8AsChars32 and Utf8AsUnicodeChar.

### Cleanup stage 3. 250 tests pass on macOS (10 skipped). Linux and Windows not built before pushing; settings and dictionary windows not hand-tested. The `config_dialog.cc` part of `1d46afa24` was not applied.

- `b62cc45c4` Replace Qt #ifdef with if constexpr in GUI components
- `1d46afa24` Replace Qt #ifdef with if constexpr in GUI dialogs and widgets.
- `b3cd3edd0` Replace CHANNEL_DEV preprocessor macros with port predicates in engine.
- `64c4cb9de` Rename the internal SPELLING_CORRECTION attributes to READING_CORRECTION.
- `0ee75dd8f` Select platform IPC backends via mozc_select in ipc/BUILD.
- `e8463bd27` Remove unused C++ header codegen modes from data generators

## Take with a platform check (13)

Build tooling; only CI or a package build can verify it.

### Windows toolchain and workflow. Your windows.yaml differs from upstream.

- `6559df1a0` bzlmod: Update `rules_cc` to 0.2.22 (#1557)
- `1527a4cd1` Update Windows LLVM build dependency from 20.1.1 to 23.1.6.
- `3e50599d5` Use zstd LLVM archives with Python 3.14+ (#1631)
- `da09f2cf3` Set CRT features explicitly in the transition (#1632)
- `ebe10d6c8` Port `BAZEL_*OPTS` support to clang-cl x86 patch (#1633)
- `18129c1b7` Use pwsh instead of cmd in Windows GitHub Actions workflow.

### Qt build script. Includes dropping print support and other unused Qt features.

- `105805b00` Refactor build_qt.py helpers and make QT_CONFIGURE_COMMON immutable.
- `8d9df2af8` Extract Qt source archive once and build out-of-source in build_qt.py.
- `8a3d9b46f` Skip separate Qt host-tools build for native builds in build_qt.py.
- `d24042b1c` Disable unused freetype, permissions, and printsupport features in Qt builds.
- `de4c799c9` Add --fastbuild mode to build_qt.py to skip shipping optimizations.
- `e16f149f3` Import progress_printer and vs_util as modules in build_qt.py.

### Test settings and unused Bazel configs.

- `85866c039` Serialize local execution and raise timeout for macOS Objective-C tests.

## Skip (11)

Little value for marinaMoji as far as I can tell.

### Dev-channel checks in the GUI. Conflicts with our settings and statistics code; only affects dev-channel builds.

- `29072a93e` Replace CHANNEL_DEV preprocessor macros with port predicates in gui.

### Flags for Google experiments (defaults unchanged).

- `ae82401a7` Add disable_user_segment_history_rewriter_mode flag for UserSegmentHistoryRewriter feature ablation.
- `00724c6d6` Add typing_correction_beam_width Mendel flag to DecoderExperimentParams.
- `a4541df29` Remove mozc_ngram_nwp_use_precomputed_top_states client flag.
- `27f2b8af5` Add Mendel flags to disable the kana modifier insensitive dictionary lookup.

### Benchmarks.

- `d8df0c864` Add Table and Trie microbenchmarks.
- `7b405d141` Require an explicit --benchmark_filter flag to run benchmarks in gtest_main.
- `517d964d6` Add composer, engine, session, and system dictionary benchmark tests.
- `06e3173f2` Add benchmark test files.

### Support for projects that use Mozc as a Bazel dependency.

- `dd0045760` Enforce C++20 or later with #error in port.h and client_interface.h.
- `04d909a1a` Fix MODULE.bazel and repo rules when Mozc is used as a Bzlmod dependency.
