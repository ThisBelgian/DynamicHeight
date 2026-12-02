-- include subprojects
includes("lib/commonlibf4")

-- set project constants
set_project("DynamicHeight")
set_version("1.0.0")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")

-- add common rules
add_rules("mode.debug", "mode.releasedbg")
add_rules("plugin.vsxmake.autoupdate")

-- define targets
target("DynamicHeight")
    add_rules("commonlibf4.plugin", {
        name = "DynamicHeight",
        author = "ThisBelgian",
        description = "Lowers the player's collision when crouching, driven by the vanilla animation"
    })

    -- add src files
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")

    -- ship the ini next to the dll
    add_installfiles("DynamicHeight.ini", { prefixdir = "F4SE/Plugins" })
