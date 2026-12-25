package dev.novuslang.intellij.actions

import com.intellij.openapi.actionSystem.ActionUpdateThread
import com.intellij.openapi.actionSystem.AnAction
import com.intellij.openapi.actionSystem.AnActionEvent
import com.intellij.openapi.actionSystem.CommonDataKeys
import com.intellij.openapi.vfs.VirtualFile
import dev.novuslang.intellij.run.NovusExecutor

private val ALL_NOVUS_EXTS = setOf("nv", "nvh", "nvmd")
private val COMPONENT_EXTS = setOf("nvh", "nvmd")

abstract class NovusFileCommandAction(
    private val command: String,
    private val extraArgs: String = "",
    private val allowedExts: Set<String> = ALL_NOVUS_EXTS,
    private val titlePrefix: String = "Novus"
) : AnAction() {
    override fun getActionUpdateThread(): ActionUpdateThread = ActionUpdateThread.BGT

    override fun update(event: AnActionEvent) {
        val file = event.getData(CommonDataKeys.VIRTUAL_FILE)
        val ext = file?.extension?.lowercase()
        event.presentation.isEnabledAndVisible = event.project != null && ext in allowedExts
    }

    override fun actionPerformed(event: AnActionEvent) {
        val project = event.project ?: return
        val file = event.getData(CommonDataKeys.VIRTUAL_FILE) ?: return
        runOnFile(project, file)
    }

    protected open fun runOnFile(project: com.intellij.openapi.project.Project, file: VirtualFile) {
        val workDir = file.parent?.path ?: project.basePath ?: ""
        NovusExecutor.execute(project, "$titlePrefix ${file.name}", command, file.path, extraArgs, workDir)
    }
}

class NovusRunFileAction : NovusFileCommandAction("run", "", ALL_NOVUS_EXTS, "Run")
class NovusBuildFileAction : NovusFileCommandAction("build", "", ALL_NOVUS_EXTS, "Build")
class NovusRunWindowAction : NovusFileCommandAction("run", "--window", COMPONENT_EXTS, "Run Window")
class NovusBuildWindowAction : NovusFileCommandAction("build", "--window", COMPONENT_EXTS, "Build Window")
class NovusCheckFileAction : NovusFileCommandAction("check", "", ALL_NOVUS_EXTS, "Check")
class NovusWatchFileAction : NovusFileCommandAction("watch", "", ALL_NOVUS_EXTS, "Watch")
class NovusTestFileAction : NovusFileCommandAction("test", "--verbose", setOf("nv"), "Test")
class NovusFormatFileAction : NovusFileCommandAction("fmt", "", setOf("nv"), "Format")
class NovusBuildLibraryAction : NovusFileCommandAction("lib", "--rust --java", setOf("nv"), "Build Library")
class NovusBundleAppAction : NovusFileCommandAction("bundle", "", ALL_NOVUS_EXTS, "Bundle")
class NovusConvertCAction : NovusFileCommandAction("convert", "", setOf("c", "cpp", "cc", "cxx", "h", "hpp", "hxx"), "Convert C/C++")
