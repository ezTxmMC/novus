package dev.novuslang.intellij

import dev.novuslang.intellij.settings.NovusBinaryLocator
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertFalse
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test
import org.junit.jupiter.api.io.TempDir
import java.nio.file.Files
import java.nio.file.Path

class NovusBinaryLocatorTest {
    @Test
    fun prefersConfiguredSettingThenWorkspaceThenEnvThenPath(@TempDir tempDir: Path) {
        val custom = createExec(tempDir.resolve("custom/novusc"))
        val wsBin = createExec(tempDir.resolve("ws/build/novusc"))
        val envBin = createExec(tempDir.resolve("env/novusc"))
        val pathBin = createExec(tempDir.resolve("pathbin/novusc"))

        val fromSetting = NovusBinaryLocator.locateCompiler(
            configuredPath = custom.toString(),
            projectBasePath = tempDir.resolve("ws").toString(),
            env = mapOf("NOVUSC" to envBin.toString(), "PATH" to pathBin.parent.toString()),
            homeDir = tempDir.toString(),
            isWindows = false
        )
        assertTrue(fromSetting.found)
        assertEquals("setting", fromSetting.source)

        val fromWs = NovusBinaryLocator.locateCompiler(
            configuredPath = "",
            projectBasePath = tempDir.resolve("ws").toString(),
            env = mapOf("NOVUSC" to envBin.toString(), "PATH" to pathBin.parent.toString()),
            homeDir = tempDir.toString(),
            isWindows = false
        )
        assertTrue(fromWs.found)
        assertEquals("workspace", fromWs.source)
        assertEquals(wsBin.toString(), fromWs.path)

        val fromEnv = NovusBinaryLocator.locateCompiler(
            configuredPath = "",
            projectBasePath = tempDir.resolve("empty-ws").toString(),
            env = mapOf("NOVUSC" to envBin.toString(), "PATH" to pathBin.parent.toString()),
            homeDir = tempDir.toString(),
            isWindows = false
        )
        assertTrue(fromEnv.found)
        assertEquals("env:NOVUSC", fromEnv.source)

        val fromPath = NovusBinaryLocator.locateCompiler(
            configuredPath = "",
            projectBasePath = null,
            env = mapOf("PATH" to pathBin.parent.toString()),
            homeDir = tempDir.toString(),
            isWindows = false
        )
        assertTrue(fromPath.found)
        assertEquals("PATH", fromPath.source)
    }

    @Test
    fun supportsWindowsExeAndReportsMissing(@TempDir tempDir: Path) {
        val lspExe = tempDir.resolve("home/.novus/bin/novus-lsp.exe")
        Files.createDirectories(lspExe.parent)
        Files.writeString(lspExe, "bin")

        val found = NovusBinaryLocator.locateLsp(
            configuredPath = "",
            projectBasePath = null,
            env = emptyMap(),
            homeDir = tempDir.resolve("home").toString(),
            isWindows = true
        )
        assertTrue(found.found)
        assertEquals("user-home", found.source)
        assertEquals(lspExe.toString(), found.path)

        val missing = NovusBinaryLocator.locateLsp(
            configuredPath = "",
            projectBasePath = null,
            env = emptyMap(),
            homeDir = tempDir.resolve("nobody").toString(),
            isWindows = false
        )
        assertFalse(missing.found)
        assertEquals("missing", missing.source)
    }

    private fun createExec(path: Path): Path {
        Files.createDirectories(path.parent)
        Files.writeString(path, "#!/bin/sh\n")
        path.toFile().setExecutable(true)
        return path
    }
}
