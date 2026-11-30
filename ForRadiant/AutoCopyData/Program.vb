' Recovered 2026-11-30 by decompiling the committed bin\Debug\AutoCopyData.exe (build of 2025-05-14):
' the original Program.vb was referenced by AutoCopyData.vbproj but never committed.
' Note: the project's StartupObject is AutoCopyData.My.MyApplication, so this Main is not the entry point.
Imports System.Diagnostics
Imports System.Runtime.InteropServices
Imports System.Threading
Imports System.Windows.Forms

Public Class Program
    Private Shared mutex As Mutex

    <DllImport("user32.dll")>
    Public Shared Function SetForegroundWindow(hWnd As IntPtr) As Boolean
    End Function

    Public Shared Sub Main()
        mutex = New Mutex(False, "AutoCopyDove2p0")
        If Not mutex.WaitOne(TimeSpan.Zero, True) Then
            MessageBox.Show("Mutex is already taken, bringing the window to front.")
            BringAppToFront()
        Else
            Application.Run(New MainForm())
        End If
    End Sub

    Private Shared Sub BringAppToFront()
        Dim processesByName As Process() = Process.GetProcessesByName("AutoCopyData")
        For Each process As Process In processesByName
            If process.MainWindowHandle <> IntPtr.Zero Then
                SetForegroundWindow(process.MainWindowHandle)
                Exit For
            End If
        Next
    End Sub
End Class
