package dev.novuslang.intellij.settings

import java.io.File
import java.nio.file.Files
import java.nio.file.Path

data class LocatedBinary(
    val path: String,
    val source: String,
    val found: Boolean
)

object NovusBinaryLocator {
    fun locateCompiler(
        configuredPath: String,
        projectBasePath: String?,
        env: Map<String, String> = System.getenv(),
        homeDir: String = System.getProperty("user.home") ?: "",
        isWindows: Boolean = isWindowsOs()
    ): LocatedBinary = locate("novusc", "NOVUSC", configuredPath, projectBasePath, env, homeDir, isWindows)

    fun locateLsp(
        configuredPath: String,
        projectBasePath: String?,
        env: Map<String, String> = System.getenv(),
        homeDir: String = System.getProperty("user.home") ?: "",
        isWindows: Boolean = isWindowsOs()
    ): LocatedBinary = locate("novus-lsp", "NOVUS_LSP", configuredPath, projectBasePath, env, homeDir, isWindows)

    private fun locate(
        binaryName: String,
        envKey: String,
        configuredPath: String,
        projectBasePath: String?,
        env: Map<String, String>,
        homeDir: String,
        isWindows: Boolean
    ): LocatedBinary {
        val fileName = if (isWindows && !binaryName.endsWith(".exe")) "$binaryName.exe" else binaryName
        val trimmed = configuredPath.trim()
        if (trimmed.isNotEmpty()) {
            val resolved = resolveAgainst(trimmed, projectBasePath)
            return LocatedBinary(resolved.toString(), "setting", isRunnableFile(resolved, isWindows))
        }
        if (!projectBasePath.isNullOrBlank()) {
            val workspaceBin = Path.of(projectBasePath, "build", fileName)
            if (isRunnableFile(workspaceBin, isWindows)) {
                return LocatedBinary(workspaceBin.toString(), "workspace", true)
            }
        }
        val fromEnv = env[envKey]?.trim().orEmpty()
        if (fromEnv.isNotEmpty()) {
            val envPath = Path.of(fromEnv)
            if (isRunnableFile(envPath, isWindows)) {
                return LocatedBinary(envPath.toString(), "env:$envKey", true)
            }
        }
        val pathEntries = (env["PATH"] ?: env["Path"] ?: "").split(File.pathSeparatorChar)
        for (dir in pathEntries) {
            if (dir.isBlank()) continue
            val candidate = Path.of(dir.trim(), fileName)
            if (isRunnableFile(candidate, isWindows)) {
                return LocatedBinary(candidate.toString(), "PATH", true)
            }
        }
        if (homeDir.isNotBlank()) {
            val userDirs = listOf(
                Path.of(homeDir, ".local", "bin", fileName),
                Path.of(homeDir, ".novus", "bin", fileName)
            )
            for (candidate in userDirs) {
                if (isRunnableFile(candidate, isWindows)) {
                    return LocatedBinary(candidate.toString(), "user-home", true)
                }
            }
        }
        return LocatedBinary(fileName, "missing", false)
    }

    private fun resolveAgainst(raw: String, projectBasePath: String?): Path {
        val candidate = Path.of(raw)
        if (candidate.isAbsolute || projectBasePath.isNullOrBlank()) return candidate.normalize()
        return Path.of(projectBasePath).resolve(candidate).normalize()
    }

    private fun isRunnableFile(path: Path, isWindows: Boolean): Boolean {
        if (!Files.isRegularFile(path)) return false
        if (isWindows) return true
        return Files.isExecutable(path)
    }

    private fun isWindowsOs(): Boolean =
        System.getProperty("os.name")?.lowercase()?.contains("win") == true
}
