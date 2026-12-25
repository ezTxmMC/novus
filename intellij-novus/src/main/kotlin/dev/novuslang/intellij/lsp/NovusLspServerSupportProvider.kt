@file:Suppress("DEPRECATION")

package dev.novuslang.intellij.lsp

// Uses LspServerSupportProvider / ProjectWideLspServerDescriptor for broad compatibility
// across IntelliJ Platform 2025.2 through 2026.x (incl. IntelliJ IDEA and RustRover).

import com.intellij.execution.configurations.GeneralCommandLine
import com.intellij.notification.NotificationGroupManager
import com.intellij.notification.NotificationType
import com.intellij.openapi.project.Project
import com.intellij.openapi.vfs.VirtualFile
import com.intellij.platform.lsp.api.LspServerManager
import com.intellij.platform.lsp.api.LspServerSupportProvider
import com.intellij.platform.lsp.api.ProjectWideLspServerDescriptor
import dev.novuslang.intellij.settings.NovusBinaryLocator
import dev.novuslang.intellij.settings.NovusSettings

private val LSP_EXTENSIONS = setOf("nv", "nvh", "nvmd")

class NovusLspServerSupportProvider : LspServerSupportProvider {
    override fun fileOpened(
        project: Project,
        file: VirtualFile,
        serverStarter: LspServerSupportProvider.LspServerStarter
    ) {
        if (file.extension?.lowercase() !in LSP_EXTENSIONS) return
        val settings = NovusSettings.getInstance()
        if (!settings.state.enableLsp) return
        val located = NovusBinaryLocator.locateLsp(settings.state.lspPath, project.basePath)
        if (!located.found) {
            notifyMissingLsp(project, located.path)
            return
        }
        serverStarter.ensureServerStarted(NovusLspServerDescriptor(project, located.path))
    }

    private fun notifyMissingLsp(project: Project, binary: String) {
        NotificationGroupManager.getInstance()
            .getNotificationGroup("Novus")
            .createNotification(
                "novus-lsp not found",
                "Could not locate '$binary'. Build with 'make lsp', run install.sh, or configure it under Settings -> Tools -> Novus.",
                NotificationType.WARNING
            )
            .notify(project)
    }
}

class NovusLspServerDescriptor(
    project: Project,
    private val lspBinaryPath: String
) : ProjectWideLspServerDescriptor(project, "Novus Language Server") {
    override fun isSupportedFile(file: VirtualFile): Boolean =
        file.extension?.lowercase() in LSP_EXTENSIONS

    override fun createCommandLine(): GeneralCommandLine {
        val cmd = GeneralCommandLine(lspBinaryPath, "--stdio")
            .withParentEnvironmentType(GeneralCommandLine.ParentEnvironmentType.CONSOLE)
        val basePath = project.basePath
        if (!basePath.isNullOrBlank()) {
            cmd.withWorkDirectory(basePath)
        }
        return cmd
    }

    override fun createInitializationOptions(): Any =
        mapOf("novus" to NovusSettings.getInstance().toLspConfigMap(project.basePath))
}

class PlatformNovusLspRestarter : NovusLspRestarter {
    override fun restart(project: Project) {
        LspServerManager.getInstance(project).stopAndRestartIfNeeded(NovusLspServerSupportProvider::class.java)
    }
}
