package dev.novuslang.intellij.run

import com.intellij.openapi.fileChooser.FileChooserDescriptorFactory
import com.intellij.openapi.options.SettingsEditor
import com.intellij.openapi.project.Project
import com.intellij.openapi.ui.ComboBox
import com.intellij.openapi.ui.TextFieldWithBrowseButton
import com.intellij.ui.components.JBTextField
import com.intellij.util.ui.FormBuilder
import javax.swing.JComponent

class NovusRunConfigurationEditor(project: Project) : SettingsEditor<NovusRunConfiguration>() {
    private val commandBox = ComboBox(arrayOf("run", "build", "test", "check", "watch", "bundle", "lib", "convert", "deps", "update", "doctor")).apply {
        isEditable = true
    }
    private val targetField = TextFieldWithBrowseButton().apply {
        addBrowseFolderListener(
            project,
            FileChooserDescriptorFactory.createSingleFileNoJarsDescriptor().withTitle("Select Target File")
        )
    }
    private val argsField = JBTextField()
    private val workDirField = TextFieldWithBrowseButton().apply {
        addBrowseFolderListener(
            project,
            FileChooserDescriptorFactory.createSingleFolderDescriptor().withTitle("Select Working Directory")
        )
    }

    override fun resetEditorFrom(config: NovusRunConfiguration) {
        commandBox.selectedItem = config.command
        targetField.text = config.targetFile
        argsField.text = config.extraArgs
        workDirField.text = config.workingDirectory
    }

    override fun applyEditorTo(config: NovusRunConfiguration) {
        config.command = commandBox.editor.item?.toString()?.trim().orEmpty().ifEmpty { "run" }
        config.targetFile = targetField.text.trim()
        config.extraArgs = argsField.text.trim()
        config.workingDirectory = workDirField.text.trim()
    }

    override fun createEditor(): JComponent = FormBuilder.createFormBuilder()
        .addLabeledComponent("Command:", commandBox)
        .addLabeledComponent("Target file:", targetField)
        .addLabeledComponent("Extra arguments:", argsField)
        .addLabeledComponent("Working directory:", workDirField)
        .panel
}
