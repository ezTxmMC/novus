package dev.novuslang.intellij.run

import com.intellij.execution.configurations.RunConfigurationOptions

class NovusRunConfigurationOptions : RunConfigurationOptions() {
    private val commandProp = string("run").provideDelegate(this, "command")
    private val targetFileProp = string("").provideDelegate(this, "targetFile")
    private val extraArgsProp = string("").provideDelegate(this, "extraArgs")
    private val workingDirProp = string("").provideDelegate(this, "workingDirectory")

    var command: String
        get() = commandProp.getValue(this) ?: "run"
        set(value) = commandProp.setValue(this, value)

    var targetFile: String
        get() = targetFileProp.getValue(this) ?: ""
        set(value) = targetFileProp.setValue(this, value)

    var extraArgs: String
        get() = extraArgsProp.getValue(this) ?: ""
        set(value) = extraArgsProp.setValue(this, value)

    var workingDirectory: String
        get() = workingDirProp.getValue(this) ?: ""
        set(value) = workingDirProp.setValue(this, value)
}
