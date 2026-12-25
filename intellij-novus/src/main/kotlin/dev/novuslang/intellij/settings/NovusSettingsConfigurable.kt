package dev.novuslang.intellij.settings

import com.intellij.openapi.fileChooser.FileChooserDescriptorFactory
import com.intellij.openapi.options.BoundConfigurable
import com.intellij.openapi.project.ProjectManager
import com.intellij.openapi.ui.DialogPanel
import com.intellij.ui.dsl.builder.AlignX
import com.intellij.ui.dsl.builder.bindIntText
import com.intellij.ui.dsl.builder.bindItem
import com.intellij.ui.dsl.builder.bindSelected
import com.intellij.ui.dsl.builder.bindText
import com.intellij.ui.dsl.builder.panel
import dev.novuslang.intellij.lsp.NovusLspLifecycle

class NovusSettingsConfigurable : BoundConfigurable("Novus") {
    private val settings: NovusSettings
        get() = NovusSettings.getInstance()

    override fun createPanel(): DialogPanel {
        val state = settings.state
        val openProjectBase = ProjectManager.getInstance().openProjects.firstOrNull()?.basePath
        val detectedCompiler = NovusBinaryLocator.locateCompiler(state.novuscPath, openProjectBase)
        val detectedLsp = NovusBinaryLocator.locateLsp(state.lspPath, openProjectBase)

        return panel {
            group("Toolchain") {
                row("novusc path:") {
                    textFieldWithBrowseButton(
                        FileChooserDescriptorFactory.createSingleFileNoJarsDescriptor().withTitle("Select novusc Binary")
                    )
                        .bindText(state::novuscPath)
                        .align(AlignX.FILL)
                        .comment(statusComment("novusc", detectedCompiler))
                }
                row("novus-lsp path:") {
                    textFieldWithBrowseButton(
                        FileChooserDescriptorFactory.createSingleFileNoJarsDescriptor().withTitle("Select novus-lsp Binary")
                    )
                        .bindText(state::lspPath)
                        .align(AlignX.FILL)
                        .comment(statusComment("novus-lsp", detectedLsp))
                }
                row {
                    checkBox("Enable novus-lsp Language Server")
                        .bindSelected(state::enableLsp)
                }
                row {
                    checkBox("Show inline gutter Run / Test icons")
                        .bindSelected(state::showGutterRunIcons)
                }
            }

            group("Diagnostics & Compiler Check") {
                row {
                    checkBox("Enable novus-lsp own syntax & semantic diagnostics")
                        .bindSelected(state::ownDiagnostics)
                }
                row("novusc check mode:") {
                    comboBox(listOf("onSave", "onType", "off"))
                        .bindItem({ state.checkMode }, { if (it != null) state.checkMode = it })
                }
                row("Check timeout (seconds):") {
                    intTextField(1..600)
                        .bindIntText(state::checkTimeoutSeconds)
                }
                row {
                    checkBox("Explicit auto-imports on completion")
                        .bindSelected(state::explicitImports)
                }
            }

            group("Pureline Style Lint") {
                row {
                    checkBox("Enable Pureline style checks (PL-CF-002, PL-FN-001, PL-STRUCT-001/002, PL-NAME-001)")
                        .bindSelected(state::purelineEnabled)
                }
                row {
                    checkBox("Flag plain else branches (PL-CF-002)")
                        .bindSelected(state::purelineFlagPlainElse)
                }
                row("Max lines per file:") {
                    intTextField(10..2000)
                        .bindIntText(state::purelineMaxLinesPerFile)
                }
                row("Max files per folder:") {
                    intTextField(1..200)
                        .bindIntText(state::purelineMaxFilesPerFolder)
                }
                row("Max lines per function:") {
                    intTextField(5..500)
                        .bindIntText(state::purelineFunctionMaxLines)
                }
            }
        }
    }

    override fun apply() {
        super.apply()
        NovusLspLifecycle.restartAllProjects()
    }

    private fun statusComment(label: String, found: LocatedBinary): String {
        if (found.found) return "Detected (${found.source}): ${found.path}"
        return "Leave empty for auto-detection. Currently not found ($label)."
    }
}
