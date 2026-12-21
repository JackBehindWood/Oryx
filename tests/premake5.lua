-- Test executable
project "Tests"
    kind "ConsoleApp"
    forge.project_defaults()

    pchheader "TestPch.h"
    pchsource "TestPch.cpp"

    -- main.cpp defines DOCTEST_CONFIG_IMPLEMENT, which the precompiled doctest.h would already have skipped.
    filter "files:main.cpp"
        flags { "NoPCH" }
    filter {}

    files {
        "**.h",
        "**.hpp",
        "**.cpp",
    }

    -- vendor/doctest is the upstream doctest submodule: exclude its own
    -- tests/examples/scripts from our project, we only need its header.
    forge.header_dependency("doctest", "doctest")

    -- Oasis's game/strategy sources are compiled in (not the Oasis executable's app/UI code) so their rules are unit-testable.
    files {
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Game/TicTacToeGame.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Game/TicTacToePresenter.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Game/HexapawnGame.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Game/HexapawnPresenter.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Core/Options.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Core/OasisLayer.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Core/OasisMenus.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Core/RecordingObserver.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Core/SimulationRequest.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Core/SyntheticTreeObserver.cpp",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src/Oasis/Strategy/TicTacToeHeuristicStrategy.cpp",
    }

    includedirs {
        ".",
        "%{_MAIN_SCRIPT_DIR}/Oasis/src",
        "%{_MAIN_SCRIPT_DIR}/Oryx/src",
        "%{_MAIN_SCRIPT_DIR}/Oryx/backends/Null",
        forge.include("spdlog"),
        forge.include("stb"),
    }

    defines {
        "SPDLOG_COMPILED_LIB",
        "OX_TEST_DATA_DIR=\"tests/data\"",
        -- A literal path, deliberately not %{wks.location}-based: that token (like every
        -- location-relative token) resolves relative to the generated build file's own
        -- directory (build/), which is right for targetdir/objdir (make runs from there) but
        -- wrong here - this is read by compiled code at run time, when the process's cwd is
        -- wherever it was launched from (repo root, under uv run forge test / build all).
        "OX_BUILD_OUTPUT_DIR=\"" .. "build/bin/" .. outputdir .. "\"",
    }
    useOryxPython()
    useOryxGraphics()
    useOryxLogCapture()
    if not graphicsEnabled() then
        removefiles { "unit/Renderer/**", "unit/Interface/**", "unit/Dashboard/View/**", "unit/Dashboard/Workbench/**", "unit/Dashboard/test_replay_roundtrip.cpp", "unit/Devtools/**", "unit/Graphics/**", "unit/Shaders/**", "unit/Board/Graphics/**", "unit/Assets/test_gpu_*", "benchmark/bench_im_context.cpp", "benchmark/bench_gui.cpp" }
    end

    useOryxWholeArchive()
    useOryxAllocationCensus()
    links {
        "spdlog",
    }
    linkPython()
