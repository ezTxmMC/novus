package dev.novuslang.intellij.settings

import com.intellij.openapi.application.ApplicationManager
import com.intellij.openapi.components.PersistentStateComponent
import com.intellij.openapi.components.Service
import com.intellij.openapi.components.State
import com.intellij.openapi.components.Storage
import com.intellij.util.xmlb.XmlSerializerUtil

@Service(Service.Level.APP)
@State(name = "NovusSettings", storages = [Storage("novus.xml")])
class NovusSettings : PersistentStateComponent<NovusSettings.State> {
    data class State(
        var novuscPath: String = "",
        var lspPath: String = "",
        var enableLsp: Boolean = true,
        var ownDiagnostics: Boolean = true,
        var checkMode: String = "onSave",
        var checkTimeoutSeconds: Int = 60,
        var purelineEnabled: Boolean = false,
        var purelineFlagPlainElse: Boolean = false,
        var purelineFunctionMaxLines: Int = 50,
        var purelineMaxLinesPerFile: Int = 200,
        var purelineMaxFilesPerFolder: Int = 10,
        var explicitImports: Boolean = true,
        var showGutterRunIcons: Boolean = true
    )

    private var state = State()

    override fun getState(): State = state

    override fun loadState(loaded: State) {
        XmlSerializerUtil.copyBean(loaded, state)
    }

    fun toLspConfigMap(projectBasePath: String?): Map<String, Any> {
        val novusc = NovusBinaryLocator.locateCompiler(state.novuscPath, projectBasePath)
        return mapOf(
            "diagnostics" to mapOf("own" to state.ownDiagnostics),
            "check" to mapOf(
                "mode" to state.checkMode,
                "novuscPath" to if (novusc.found) novusc.path else state.novuscPath,
                "timeoutSeconds" to state.checkTimeoutSeconds
            ),
            "pureline" to mapOf(
                "enabled" to state.purelineEnabled,
                "flagPlainElse" to state.purelineFlagPlainElse,
                "functionMaxLines" to state.purelineFunctionMaxLines,
                "maxLinesPerFile" to state.purelineMaxLinesPerFile,
                "maxFilesPerFolder" to state.purelineMaxFilesPerFolder
            ),
            "imports" to mapOf("explicit" to state.explicitImports)
        )
    }

    companion object {
        fun getInstance(): NovusSettings =
            ApplicationManager.getApplication().getService(NovusSettings::class.java)
    }
}
