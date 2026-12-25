package dev.novuslang.intellij.run

import com.intellij.execution.configurations.ConfigurationFactory
import com.intellij.execution.configurations.ConfigurationTypeBase
import com.intellij.execution.configurations.RunConfiguration
import com.intellij.openapi.components.BaseState
import com.intellij.openapi.project.Project
import dev.novuslang.intellij.lang.NovusIcons

class NovusRunConfigurationType : ConfigurationTypeBase(
    ID,
    "Novus",
    "Run, build, test, or bundle a Novus program or component",
    NovusIcons.FILE
) {
    init {
        addFactory(NovusRunConfigurationFactory(this))
    }

    companion object {
        const val ID = "NovusRunConfiguration"
    }
}

class NovusRunConfigurationFactory(type: NovusRunConfigurationType) : ConfigurationFactory(type) {
    override fun getId(): String = NovusRunConfigurationType.ID

    override fun createTemplateConfiguration(project: Project): RunConfiguration =
        NovusRunConfiguration(project, this, "Novus")

    override fun getOptionsClass(): Class<out BaseState> = NovusRunConfigurationOptions::class.java
}
