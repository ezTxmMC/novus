package dev.novuslang.intellij.run

import com.intellij.execution.ExecutionException
import com.intellij.execution.Executor
import com.intellij.execution.configurations.CommandLineState
import com.intellij.execution.configurations.ConfigurationFactory
import com.intellij.execution.configurations.GeneralCommandLine
import com.intellij.execution.configurations.RunConfiguration
import com.intellij.execution.configurations.RunConfigurationBase
import com.intellij.execution.configurations.RunProfileState
import com.intellij.execution.process.ColoredProcessHandler
import com.intellij.execution.process.ProcessHandler
import com.intellij.execution.process.ProcessTerminatedListener
import com.intellij.execution.runners.ExecutionEnvironment
import com.intellij.openapi.options.SettingsEditor
import com.intellij.openapi.project.Project
import com.intellij.util.execution.ParametersListUtil
import dev.novuslang.intellij.settings.NovusBinaryLocator
import dev.novuslang.intellij.settings.NovusSettings

class NovusRunConfiguration(
    project: Project,
    factory: ConfigurationFactory,
    name: String
) : RunConfigurationBase<NovusRunConfigurationOptions>(project, factory, name) {

    public override fun getOptions(): NovusRunConfigurationOptions =
        super.getOptions() as NovusRunConfigurationOptions

    var command: String
        get() = options.command
        set(value) { options.command = value }

    var targetFile: String
        get() = options.targetFile
        set(value) { options.targetFile = value }

    var extraArgs: String
        get() = options.extraArgs
        set(value) { options.extraArgs = value }

    var workingDirectory: String
        get() = options.workingDirectory
        set(value) { options.workingDirectory = value }

    override fun getConfigurationEditor(): SettingsEditor<out RunConfiguration> =
        NovusRunConfigurationEditor(project)

    override fun getState(executor: Executor, environment: ExecutionEnvironment): RunProfileState =
        NovusCommandLineState(this, environment)
}

class NovusCommandLineState(
    private val config: NovusRunConfiguration,
    environment: ExecutionEnvironment
) : CommandLineState(environment) {
    override fun startProcess(): ProcessHandler {
        val project = config.project
        val settings = NovusSettings.getInstance().state
        val compiler = NovusBinaryLocator.locateCompiler(settings.novuscPath, project.basePath)
        if (!compiler.found) {
            throw ExecutionException(
                "Could not locate 'novusc' (${compiler.path}). Install Novus or configure its path in Settings -> Tools -> Novus."
            )
        }
        val params = mutableListOf<String>()
        if (config.command.isNotBlank()) {
            params.addAll(ParametersListUtil.parse(config.command))
        }
        if (config.targetFile.isNotBlank()) {
            params.add(config.targetFile)
        }
        if (config.extraArgs.isNotBlank()) {
            params.addAll(ParametersListUtil.parse(config.extraArgs))
        }
        val workDir = config.workingDirectory.ifBlank { project.basePath ?: "." }
        val commandLine = GeneralCommandLine(compiler.path)
            .withParameters(params)
            .withWorkDirectory(workDir)
            .withParentEnvironmentType(GeneralCommandLine.ParentEnvironmentType.CONSOLE)
        val handler = ColoredProcessHandler(commandLine)
        ProcessTerminatedListener.attach(handler)
        return handler
    }
}
