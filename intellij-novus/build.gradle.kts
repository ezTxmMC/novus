plugins {
    id("java")
    kotlin("jvm") version "2.3.0"
    id("org.jetbrains.intellij.platform") version "2.20.1"
}

group = providers.gradleProperty("pluginGroup").get()
version = providers.gradleProperty("pluginVersion").get()

java {
    toolchain {
        languageVersion.set(JavaLanguageVersion.of(21))
    }
}

kotlin {
    jvmToolchain(21)
}

repositories {
    mavenCentral()
    intellijPlatform {
        defaultRepositories()
    }
}

dependencies {
    intellijPlatform {
        val localIde = providers.gradleProperty("localIde").orNull
        if (!localIde.isNullOrBlank()) {
            local(localIde)
        } else {
            intellijIdea(providers.gradleProperty("platformVersion").get())
        }
    }

    testImplementation(platform("org.junit:junit-bom:5.11.4"))
    testImplementation("org.junit.jupiter:junit-jupiter")
    testRuntimeOnly("org.junit.platform:junit-platform-launcher")
}

intellijPlatform {
    pluginConfiguration {
        id = providers.gradleProperty("pluginId")
        name = providers.gradleProperty("pluginName")
        version = providers.gradleProperty("pluginVersion")
        description = """
            Full language support for the self-hosting <b>Novus</b> programming language (<code>.nv</code>),
            native/web components (<code>.nvh</code>), and Markdown pages (<code>.nvmd</code>):
            <ul>
                <li>Native syntax highlighting, bracket/quote matching, commenter, color settings, and live templates</li>
                <li>Full <code>novus-lsp</code> integration: completion, hover, go-to-definition, references, rename, formatting, Pureline lint, C/C++/HIP header suggestions, and diagnostics</li>
                <li>Inline gutter Run / Build / Watch / Test / Native Window actions and Run Configurations</li>
                <li>Multi-module workspaces (<code>module</code>/<code>parent</code>) and <code>nvh</code> extension directives in <code>project.nv</code></li>
                <li>Integrated <code>novusc</code> toolchain actions: build, test, check, fmt, lint, lib, bundle, convert, deps, update, upgrade, doctor</li>
            </ul>
        """.trimIndent()
        vendor {
            name = "NovusLang"
            url = "https://github.com/ezTxmMC/novus"
        }
        ideaVersion {
            sinceBuild = providers.gradleProperty("pluginSinceBuild")
            untilBuild = provider { null }
        }
    }

    buildSearchableOptions = false
}

tasks {
    test {
        useJUnitPlatform()
    }
}
