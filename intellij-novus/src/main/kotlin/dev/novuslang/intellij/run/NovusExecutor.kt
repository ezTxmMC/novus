package dev.novuslang.intellij.run

import com.intellij.execution.ProgramRunnerUtil
import com.intellij.execution.RunManager
import com.intellij.execution.configurations.ConfigurationTypeUtil
import com.intellij.execution.executors.DefaultRunExecutor
import com.intellij.openapi.fileEditor.FileDocumentManager
import com.intellij.openapi.project.Project

object NovusExecutor {
    fun execute(
        project: Project,
        title: String,
        command: String,
        targetFile: String = "",
        extraArgs: String = "",
        workingDirectory: String = ""
    ) {
        FileDocumentManager.getInstance().saveAllDocuments()
        val runManager = RunManager.getInstance(project)
        val configType = ConfigurationTypeUtil.findConfigurationType(NovusRunConfigurationType::class.java)
        val factory = configType.configurationFactories.first()
        val settings = runManager.createConfiguration(title, factory)
        val config = settings.configuration as NovusRunConfiguration
        config.command = command
        config.targetFile = targetFile
        config.extraArgs = extraArgs
        config.workingDirectory = workingDirectory.ifBlank { project.basePath ?: "" }
        settings.isTemporary = true
        runManager.addConfiguration(settings)
        runManager.selectedConfiguration = settings
        ProgramRunnerUtil.executeConfiguration(settings, DefaultRunExecutor.getRunExecutorInstance())
    }
}
