package dev.novuslang.intellij.actions

import com.intellij.ide.actions.CreateFileFromTemplateAction
import com.intellij.ide.actions.CreateFileFromTemplateDialog
import com.intellij.openapi.project.DumbAware
import com.intellij.openapi.project.Project
import com.intellij.psi.PsiDirectory
import dev.novuslang.intellij.lang.NovusIcons

class NovusNewFileAction :
    CreateFileFromTemplateAction("Novus File", "Create a new Novus file, nvh component, or nvmd page", NovusIcons.FILE),
    DumbAware {

    override fun buildDialog(project: Project, directory: PsiDirectory, builder: CreateFileFromTemplateDialog.Builder) {
        builder
            .setTitle("New Novus File")
            .addKind("Novus Source (.nv)", NovusIcons.FILE, "Novus File")
            .addKind("Novus Test (*_test.nv)", NovusIcons.FILE, "Novus Test")
            .addKind("Novus Component (.nvh)", NovusIcons.FILE, "Novus Component")
            .addKind("Novus Markdown Page (.nvmd)", NovusIcons.FILE, "Novus Markdown Page")
            .addKind("Project Manifest (project.nv)", NovusIcons.FILE, "Novus Manifest")
    }

    override fun getActionName(directory: PsiDirectory?, newName: String, templateName: String?): String =
        "Create Novus File $newName"
}
