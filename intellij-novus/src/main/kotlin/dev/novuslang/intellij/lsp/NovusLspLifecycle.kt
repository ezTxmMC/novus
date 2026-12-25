package dev.novuslang.intellij.lsp

import com.intellij.openapi.application.ApplicationManager
import com.intellij.openapi.project.Project
import com.intellij.openapi.project.ProjectManager

interface NovusLspRestarter {
    fun restart(project: Project)
}

object NovusLspLifecycle {
    fun restart(project: Project) {
        val restarter = ApplicationManager.getApplication().getService(NovusLspRestarter::class.java) ?: return
        restarter.restart(project)
    }

    fun restartAllProjects() {
        val restarter = ApplicationManager.getApplication().getService(NovusLspRestarter::class.java) ?: return
        for (project in ProjectManager.getInstance().openProjects) {
            if (!project.isDisposed) {
                restarter.restart(project)
            }
        }
    }
}
