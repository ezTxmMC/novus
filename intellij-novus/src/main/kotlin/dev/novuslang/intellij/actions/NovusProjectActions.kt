package dev.novuslang.intellij.actions

import com.intellij.notification.NotificationGroupManager
import com.intellij.notification.NotificationType
import com.intellij.openapi.actionSystem.ActionUpdateThread
import com.intellij.openapi.actionSystem.AnAction
import com.intellij.openapi.actionSystem.AnActionEvent
import com.intellij.openapi.ui.Messages
import dev.novuslang.intellij.lsp.NovusLspLifecycle
import dev.novuslang.intellij.run.NovusExecutor

abstract class NovusProjectCommandAction(
    private val title: String,
    private val command: String,
    private val extraArgs: String = ""
) : AnAction() {
    override fun getActionUpdateThread(): ActionUpdateThread = ActionUpdateThread.BGT

    override fun update(event: AnActionEvent) {
        event.presentation.isEnabled = event.project != null
    }

    override fun actionPerformed(event: AnActionEvent) {
        val project = event.project ?: return
        NovusExecutor.execute(project, title, command, "", extraArgs, project.basePath ?: "")
    }
}

class NovusTestProjectAction : NovusProjectCommandAction("Novus Test Project", "test", "--verbose")
class NovusLintProjectAction : NovusProjectCommandAction("Novus Pureline Lint", "lint")
class NovusInitProjectAction : NovusProjectCommandAction("Novus Init", "init")
class NovusDepsSyncAction : NovusProjectCommandAction("Novus Deps Sync", "deps")
class NovusDepsUpdateAction : NovusProjectCommandAction("Novus Deps Update", "update")
class NovusUpgradeAction : NovusProjectCommandAction("Novus Upgrade", "upgrade")
class NovusDoctorAction : NovusProjectCommandAction("Novus Doctor", "doctor")
class NovusCacheClearAction : NovusProjectCommandAction("Novus Cache Clear", "cache clear")

class NovusRunSnippetAction : AnAction() {
    override fun getActionUpdateThread(): ActionUpdateThread = ActionUpdateThread.BGT

    override fun update(event: AnActionEvent) {
        event.presentation.isEnabled = event.project != null
    }

    override fun actionPerformed(event: AnActionEvent) {
        val project = event.project ?: return
        val code = Messages.showInputDialog(
            project,
            "Enter Novus code to execute via 'novusc -e':",
            "Run Inline Novus Snippet",
            null,
            "println 6 * 7",
            null
        )?.trim().orEmpty()
        if (code.isEmpty()) return
        val quoted = "\"" + code.replace("\\", "\\\\").replace("\"", "\\\"") + "\""
        NovusExecutor.execute(project, "Novus Snippet", "-e", "", quoted, project.basePath ?: "")
    }
}

class NovusRestartLspAction : AnAction() {
    override fun getActionUpdateThread(): ActionUpdateThread = ActionUpdateThread.BGT

    override fun update(event: AnActionEvent) {
        event.presentation.isEnabled = event.project != null
    }

    override fun actionPerformed(event: AnActionEvent) {
        val project = event.project ?: return
        NovusLspLifecycle.restart(project)
        NotificationGroupManager.getInstance()
            .getNotificationGroup("Novus")
            .createNotification("Novus Language Server restarted", NotificationType.INFORMATION)
            .notify(project)
    }
}
