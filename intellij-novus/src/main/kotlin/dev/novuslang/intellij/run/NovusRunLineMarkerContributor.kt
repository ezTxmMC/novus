package dev.novuslang.intellij.run

import com.intellij.execution.lineMarker.RunLineMarkerContributor
import com.intellij.icons.AllIcons
import com.intellij.openapi.actionSystem.AnAction
import com.intellij.openapi.actionSystem.AnActionEvent
import com.intellij.openapi.editor.Document
import com.intellij.psi.PsiDocumentManager
import com.intellij.psi.PsiElement
import com.intellij.psi.PsiWhiteSpace
import dev.novuslang.intellij.lang.NovusLanguage
import dev.novuslang.intellij.lang.NvhLanguage
import dev.novuslang.intellij.lang.NvmdLanguage
import dev.novuslang.intellij.settings.NovusSettings
import javax.swing.Icon

class NovusRunLineMarkerContributor : RunLineMarkerContributor() {
    override fun getInfo(element: PsiElement): Info? {
        if (!NovusSettings.getInstance().state.showGutterRunIcons) return null
        if (element.firstChild != null || element is PsiWhiteSpace) return null
        val file = element.containingFile ?: return null
        val lang = file.language
        if (lang != NovusLanguage && lang != NvhLanguage && lang != NvmdLanguage) return null
        val virtualFile = file.virtualFile ?: return null
        val document = PsiDocumentManager.getInstance(file.project).getDocument(file) ?: return null
        val line = document.getLineNumber(element.textRange.startOffset)
        if (!isFirstNonBlankTokenOnLine(element, document, line)) return null

        val targets = NovusTargetScanner.scan(document.text, virtualFile.name)
        val target = targets.firstOrNull { it.line == line } ?: return null
        val filePath = virtualFile.path
        val workDir = virtualFile.parent?.path ?: file.project.basePath ?: ""
        return buildMarkerInfo(target, virtualFile.name, filePath, workDir)
    }

    private fun isFirstNonBlankTokenOnLine(element: PsiElement, document: Document, line: Int): Boolean {
        val lineStart = document.getLineStartOffset(line)
        val prefix = document.charsSequence.subSequence(lineStart, element.textRange.startOffset)
        return prefix.all { it == ' ' || it == '\t' }
    }

    private fun buildMarkerInfo(target: RunnableTarget, fileName: String, filePath: String, workDir: String): Info {
        return when (target.kind) {
            TargetKind.MAIN -> Info(
                AllIcons.RunConfigurations.TestState.Run,
                arrayOf(
                    runAction("Run '$fileName'", AllIcons.Actions.Execute, "run", filePath, "", workDir),
                    runAction("Build '$fileName'", AllIcons.Actions.Compile, "build", filePath, "", workDir),
                    runAction("Watch '$fileName'", AllIcons.Actions.Refresh, "watch", filePath, "", workDir)
                )
            ) { "Run $fileName" }
            TargetKind.TEST -> {
                val testName = target.name ?: "test"
                Info(
                    AllIcons.RunConfigurations.TestState.Run,
                    arrayOf(
                        runAction("Run '$testName'", AllIcons.RunConfigurations.TestState.Run, "test", filePath, "--filter $testName --verbose", workDir),
                        runAction("Run All Tests in '$fileName'", AllIcons.RunConfigurations.TestState.Run_run, "test", filePath, "--verbose", workDir)
                    )
                ) { "Run $testName" }
            }
            TargetKind.SCRIPT -> Info(
                AllIcons.RunConfigurations.TestState.Run,
                arrayOf(
                    runAction("Run Script '$fileName'", AllIcons.Actions.Execute, "run", filePath, "", workDir),
                    runAction("Build Script '$fileName'", AllIcons.Actions.Compile, "build", filePath, "", workDir)
                )
            ) { "Run script $fileName" }
            TargetKind.COMPONENT -> Info(
                AllIcons.RunConfigurations.TestState.Run,
                arrayOf(
                    runAction("Run Window '$fileName'", AllIcons.Actions.Execute, "run", filePath, "--window", workDir),
                    runAction("Serve '$fileName' on :8080", AllIcons.Nodes.WebFolder, "run", filePath, "--serve", workDir),
                    runAction("Build Desktop App '$fileName'", AllIcons.Actions.Compile, "build", filePath, "--window", workDir)
                )
            ) { "Run $fileName" }
        }
    }

    private fun runAction(
        label: String,
        icon: Icon,
        command: String,
        targetFile: String,
        extraArgs: String,
        workDir: String
    ): AnAction = object : AnAction(label, null, icon) {
        override fun actionPerformed(event: AnActionEvent) {
            val project = event.project ?: return
            NovusExecutor.execute(project, label, command, targetFile, extraArgs, workDir)
        }
    }
}
