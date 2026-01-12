import com.android.build.gradle.LibraryExtension

allprojects {
    repositories {
        google()
        mavenCentral()
    }
}

val newBuildDir: Directory =
    rootProject.layout.buildDirectory
        .dir("../../build")
        .get()
rootProject.layout.buildDirectory.value(newBuildDir)

subprojects {
    val newSubprojectBuildDir: Directory = newBuildDir.dir(project.name)
    project.layout.buildDirectory.value(newSubprojectBuildDir)
}
subprojects {
    project.evaluationDependsOn(":app")
}

// AGP 8+ requires a namespace for every Android module.
// Some older Flutter plugins still omit it (e.g. flutter_bluetooth_serial).
// Set a stable default namespace for Android library modules as soon as the
// Android plugin is applied (avoid afterEvaluate; it can fail if already evaluated).
subprojects {
    plugins.withId("com.android.library") {
        extensions.findByType<LibraryExtension>()?.apply {
            val existingNamespace = try {
                namespace
            } catch (_: Throwable) {
                null
            }

            if (existingNamespace.isNullOrBlank()) {
                namespace = "com.example.${project.name.replace('-', '_')}"
            }
        }
    }
}

tasks.register<Delete>("clean") {
    delete(rootProject.layout.buildDirectory)
}
