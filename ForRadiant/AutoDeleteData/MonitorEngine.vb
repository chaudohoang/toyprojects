' Recovered 2026-11-30 by decompiling the committed ForRadiant\bin\Debug\AutoDeleteData\AutoDeleteData.exe
' (build of 2026-10-09). The original MonitorEngine.vb was added to AutoDeleteData.vbproj in commit 911e84ca
' but the file itself was never committed. Logic is reproduced from the IL; original comments and local
' variable names are lost.
'
' The monitor engine: one long-running worker per grid row (folder clean-up slots from dataGridView1, disk
' space slots from dataGridView2). Each worker waits WaitSeconds, runs one pass, repeats. A UI timer renders
' the countdown cells, restarts dead workers (watchdog) and restarts the whole engine at ScheduledRestartHours.
' Settings the workers need are snapshotted on the UI thread by RefreshMonitorConfig.
Imports System
Imports System.Collections.Concurrent
Imports System.Collections.Generic
Imports System.Diagnostics
Imports System.IO
Imports System.Linq
Imports System.Text.RegularExpressions
Imports System.Threading
Imports System.Threading.Tasks
Imports System.Windows.Forms
Imports Microsoft.VisualBasic

Namespace AutoDeleteData
    Partial Public Class MainForm

        Friend Class MonitorSlot
            Public Kind As Integer                 ' SlotKindFolder / SlotKindDisk
            Public RowIndex As Integer
            Public Name As String = ""
            Public WaitSeconds As Integer = 60
            Public FolderPath As String = ""
            Public Period As Integer
            Public SubFolderLevel As Integer
            Public DriveLetter As String = ""
            Public MinimumGB As Double
            Public LogDir As String = ""
            Public LogPrefix As String = ""
            Public State As Integer = SlotStateIdle
            Public NextRunUtcTicks As Long
            Public Worker As Task
            Public RunCount As Long
            Public ErrorCount As Long
            Public RestartCount As Long
            Public LastError As String = ""
            Public LastRestartUtc As DateTime = DateTime.MinValue
            Public LastPassSeconds As Long
        End Class

        Private Const SlotKindFolder As Integer = 0
        Private Const SlotKindDisk As Integer = 1
        Private Const SlotStateIdle As Integer = 0
        Private Const SlotStateWaiting As Integer = 1
        Private Const SlotStateWorking As Integer = 2
        Private Const MinWaitSeconds As Integer = 5
        Private Const MinRestartIntervalSeconds As Integer = 5

        Private monitorSlots As New List(Of MonitorSlot)()
        Private monitorCts As CancellationTokenSource
        Private monitorRunning As Boolean
        Protected WithEvents monitorUiTimer As System.Windows.Forms.Timer

        ' Local hours at which the engine is restarted from scratch.
        Private Shared ReadOnly ScheduledRestartHours As Integer() = New Integer() {0, 12}
        Private lastScheduledRestartBoundary As DateTime = DateTime.MinValue
        Private scheduledRestartCount As Long

        ' Snapshot of the settings controls, read by the worker threads.
        Private cfgExcludeFileNames As New List(Of String)()
        Private cfgExcludeFolderNames As New List(Of String)()
        Private cfgExcludeFolderPaths As New List(Of String)()
        Private cfgSkipFileLastCreationTime As Boolean
        Private cfgSkipFolderLastCreationTime As Boolean
        Private cfgFileMinutesToSkipText As String = ""
        Private cfgFolderMinutesToSkipText As String = ""

        Private Shared ReadOnly wildcardRegexCache As New ConcurrentDictionary(Of String, Regex)()

        ' Must run on the UI thread.
        Friend Sub RefreshMonitorConfig()
            Try
                cfgExcludeFileNames = SplitSettingLines(txtExcludeFileNames.Text)
                cfgExcludeFolderNames = SplitSettingLines(txtExcludeFolderNames.Text)
                cfgExcludeFolderPaths = SplitSettingLines(txtExcludeFolderPaths.Text)
                cfgSkipFileLastCreationTime = chkSkipFileLastCreationTime.Checked
                cfgSkipFolderLastCreationTime = chkSkipFolderLastCreationTime.Checked
                cfgFileMinutesToSkipText = txtFileLastCreationTimeToSkip.Text
                cfgFolderMinutesToSkipText = txtFolderLastCreationTimeToSkip.Text
            Catch ex As Exception
            End Try
        End Sub

        Private Shared Function SplitSettingLines(text As String) As List(Of String)
            If String.IsNullOrEmpty(text) Then Return New List(Of String)()
            Return New List(Of String)(text.Split(New String() {Environment.NewLine}, StringSplitOptions.RemoveEmptyEntries))
        End Function

        ' Case-insensitive * / ? wildcard match, compiled once per pattern.
        Friend Shared Function WildcardRegex(pattern As String) As Regex
            Return wildcardRegexCache.GetOrAdd(pattern,
                Function(p) New Regex("^" & Regex.Escape(p).Replace("\*", ".*").Replace("\?", ".") & "$",
                                      RegexOptions.IgnoreCase Or RegexOptions.Compiled))
        End Function

        Friend Sub StartMonitorEngine()
            StopMonitorEngine()
            RefreshMonitorConfig()
            monitorSlots = BuildMonitorSlots()
            monitorCts = New CancellationTokenSource()
            monitorRunning = True
            lastScheduledRestartBoundary = CurrentRestartBoundary(DateAndTime.Now)
            TuneCountdownColumns()
            For Each slot As MonitorSlot In monitorSlots
                StartSlotWorker(slot)
            Next
            If monitorUiTimer Is Nothing Then
                monitorUiTimer = New System.Windows.Forms.Timer()
                monitorUiTimer.Interval = 500
            End If
            monitorUiTimer.Start()
        End Sub

        Friend Sub StopMonitorEngine()
            monitorRunning = False
            If monitorUiTimer IsNot Nothing Then monitorUiTimer.Stop()
            If monitorCts IsNot Nothing Then
                Try
                    monitorCts.Cancel()
                Catch ex As Exception
                End Try
            End If

            Dim sw As Stopwatch = Stopwatch.StartNew()
            While sw.ElapsedMilliseconds < 2000 AndAlso monitorSlots.Any(Function(s) s.Worker IsNot Nothing AndAlso Not s.Worker.IsCompleted)
                Thread.Sleep(50)
            End While
            sw.Stop()

            For Each slot As MonitorSlot In monitorSlots
                ' observe a faulted task so its exception is not reported as unobserved
                If slot.Worker IsNot Nothing AndAlso slot.Worker.IsFaulted Then
                    Dim ignored As AggregateException = slot.Worker.Exception
                End If
                slot.Worker = Nothing
                slot.State = SlotStateIdle
            Next
            ClearCountdownCells()

            If monitorCts IsNot Nothing Then
                Try
                    monitorCts.Dispose()
                Catch ex As Exception
                End Try
                monitorCts = Nothing
            End If
            monitorSlots = New List(Of MonitorSlot)()
        End Sub

        ' dataGridView1: 0 folder, 1 wait s, 2 period, 3 subfolder level, 4 countdown
        ' dataGridView2: 0 drive, 1 wait s, 2 minimum GB, 3 countdown
        Private Function BuildMonitorSlots() As List(Of MonitorSlot)
            Dim slots As New List(Of MonitorSlot)()
            Dim logDir As String = ResolveLogDirectory()

            If dataGridView1 IsNot Nothing AndAlso chkMonitorFolders.Checked Then
                For i As Integer = 0 To dataGridView1.RowCount - 1
                    Dim v As Object = dataGridView1.Rows(i).Cells(0).Value
                    If v Is Nothing OrElse String.IsNullOrWhiteSpace(v.ToString()) Then Continue For
                    Dim slot As New MonitorSlot()
                    slot.Kind = SlotKindFolder
                    slot.RowIndex = i
                    slot.FolderPath = v.ToString().Trim()
                    slot.Name = slot.FolderPath
                    slot.WaitSeconds = ClampWait(CellInt(dataGridView1, i, 1, 60))
                    slot.Period = CellInt(dataGridView1, i, 2, 3)
                    slot.SubFolderLevel = CellInt(dataGridView1, i, 3, 0)
                    slot.LogDir = logDir
                    slot.LogPrefix = "autodeletedatalog_" & slot.FolderPath.Replace("\", "-").Replace(":", "")
                    slots.Add(slot)
                Next
            End If

            If dataGridView2 IsNot Nothing AndAlso chkMonitorDisk.Checked Then
                For j As Integer = 0 To dataGridView2.RowCount - 1
                    Dim v As Object = dataGridView2.Rows(j).Cells(0).Value
                    If v Is Nothing OrElse String.IsNullOrWhiteSpace(v.ToString()) Then Continue For
                    Dim slot As New MonitorSlot()
                    slot.Kind = SlotKindDisk
                    slot.RowIndex = j
                    slot.DriveLetter = v.ToString().Trim()
                    slot.Name = "Drive " & slot.DriveLetter
                    slot.WaitSeconds = ClampWait(CellInt(dataGridView2, j, 1, 60))
                    slot.MinimumGB = CellDouble(dataGridView2, j, 2, 30.0)
                    slot.LogDir = logDir
                    slot.LogPrefix = "autocheckdisklog_" & slot.DriveLetter
                    slots.Add(slot)
                Next
            End If
            Return slots
        End Function

        ' Log folder from the settings text box; falls back to <appdir>\Log.
        Private Function ResolveLogDirectory() As String
            Dim configured As String = txtLogpath.Text
            If Not String.IsNullOrWhiteSpace(configured) Then
                Try
                    If Not Directory.Exists(configured) Then Directory.CreateDirectory(configured)
                    If Directory.Exists(configured) Then Return configured
                Catch ex As Exception
                End Try
            End If
            Return Path.Combine(appdir, "Log")
        End Function

        Private Function SlotLogPath(slot As MonitorSlot) As String
            Return Path.Combine(slot.LogDir, slot.LogPrefix & "_" & DateAndTime.Now.ToString("yyyyMMdd") & ".txt")
        End Function

        Private Shared Function ClampWait(seconds As Integer) As Integer
            If seconds < MinWaitSeconds Then Return MinWaitSeconds
            Return seconds
        End Function

        Private Shared Function CellInt(grid As DataGridView, row As Integer, col As Integer, fallback As Integer) As Integer
            Try
                Dim v As Object = grid.Rows(row).Cells(col).Value
                If v Is Nothing Then Return fallback
                Dim result As Integer
                If Integer.TryParse(v.ToString().Trim(), result) Then Return result
            Catch ex As Exception
            End Try
            Return fallback
        End Function

        Private Shared Function CellDouble(grid As DataGridView, row As Integer, col As Integer, fallback As Double) As Double
            Try
                Dim v As Object = grid.Rows(row).Cells(col).Value
                If v Is Nothing Then Return fallback
                Dim result As Double
                If Double.TryParse(v.ToString().Trim(), result) Then Return result
            Catch ex As Exception
            End Try
            Return fallback
        End Function

        Private Sub StartSlotWorker(slot As MonitorSlot)
            If monitorCts Is Nothing OrElse monitorCts.IsCancellationRequested Then Return
            Dim token As CancellationToken = monitorCts.Token
            slot.State = SlotStateWaiting
            Interlocked.Exchange(slot.NextRunUtcTicks, DateTime.UtcNow.AddSeconds(slot.WaitSeconds).Ticks)
            slot.Worker = Task.Factory.StartNew(Sub() RunSlotLoop(slot, token), token,
                                                TaskCreationOptions.LongRunning, TaskScheduler.Default)
        End Sub

        ' Wait WaitSeconds (cancellable), run one pass, repeat. A failed pass is logged and the loop continues.
        Private Sub RunSlotLoop(slot As MonitorSlot, token As CancellationToken)
            While Not token.IsCancellationRequested
                Try
                    slot.State = SlotStateWaiting
                    Interlocked.Exchange(slot.NextRunUtcTicks, DateTime.UtcNow.AddSeconds(slot.WaitSeconds).Ticks)
                    Dim waitMs As Long = 1000L * CLng(slot.WaitSeconds)
                    Dim sw As Stopwatch = Stopwatch.StartNew()
                    While sw.ElapsedMilliseconds < waitMs
                        If token.WaitHandle.WaitOne(250) Then Return
                    End While
                    sw.Stop()
                    If token.IsCancellationRequested Then Exit While

                    slot.State = SlotStateWorking
                    Dim passSw As Stopwatch = Stopwatch.StartNew()
                    RunSlotPass(slot)
                    passSw.Stop()
                    slot.LastPassSeconds = passSw.ElapsedMilliseconds \ 1000
                    slot.RunCount += 1
                Catch ex As OperationCanceledException
                    Exit While
                Catch ex As Exception
                    slot.ErrorCount += 1
                    slot.LastError = ex.Message
                    SafeWriteLog(SlotLogPath(slot), Stamp() & "PASS FAILED (" & slot.Name & ") : " & ex.ToString() & Environment.NewLine)
                    If token.WaitHandle.WaitOne(2000) Then Exit While
                End Try
            End While
        End Sub

        Private Sub RunSlotPass(slot As MonitorSlot)
            Dim logpath As String = SlotLogPath(slot)
            If slot.Kind = SlotKindFolder Then
                DeleteCurrentAtPeriod(slot.FolderPath, slot.Period, slot.SubFolderLevel, logpath)
            Else
                CheckDiskSpace(slot.DriveLetter, slot.MinimumGB, logpath)
            End If
        End Sub

        Private Sub monitorUiTimer_Tick(sender As Object, e As EventArgs) Handles monitorUiTimer.Tick
            If Not monitorRunning Then Return
            Try
                Dim boundary As DateTime = CurrentRestartBoundary(DateAndTime.Now)
                If boundary > lastScheduledRestartBoundary Then
                    DoScheduledRestart()
                    Return
                End If
                If boundary < lastScheduledRestartBoundary Then
                    ' the clock went backwards: re-arm instead of waiting for the old boundary
                    lastScheduledRestartBoundary = boundary
                    For Each slot As MonitorSlot In monitorSlots
                        SafeWriteLog(SlotLogPath(slot), Stamp() & "SCHEDULE RE-ARMED : clock moved backwards, next restart boundary is now " &
                                     boundary.ToString("yyyyMMdd HH:mm") & Environment.NewLine)
                    Next
                    Return
                End If
                For Each slot As MonitorSlot In monitorSlots
                    RenderSlot(slot)
                    WatchdogSlot(slot)
                Next
            Catch ex As Exception
            End Try
        End Sub

        ' The most recent ScheduledRestartHours boundary at or before nowLocal (yesterday's last one if none today).
        Private Shared Function CurrentRestartBoundary(nowLocal As DateTime) As DateTime
            Dim best As DateTime = DateTime.MinValue
            For Each hour As Integer In ScheduledRestartHours
                Dim candidate As New DateTime(nowLocal.Year, nowLocal.Month, nowLocal.Day, hour, 0, 0)
                If candidate <= nowLocal AndAlso candidate > best Then best = candidate
            Next
            If best = DateTime.MinValue Then
                Dim yesterday As DateTime = nowLocal.Date.AddDays(-1.0)
                For Each hour As Integer In ScheduledRestartHours
                    Dim candidate As New DateTime(yesterday.Year, yesterday.Month, yesterday.Day, hour, 0, 0)
                    If candidate > best Then best = candidate
                Next
            End If
            Return best
        End Function

        Private Sub DoScheduledRestart()
            Dim boundary As DateTime = CurrentRestartBoundary(DateAndTime.Now)
            lastScheduledRestartBoundary = boundary
            scheduledRestartCount += 1
            For Each slot As MonitorSlot In monitorSlots
                SafeWriteLog(SlotLogPath(slot), Stamp() & "SCHEDULED RESTART (" & boundary.ToString("yyyyMMdd HH:mm") &
                             ") : restarting monitoring for " & slot.Name & ". Passes run since last restart = " & slot.RunCount &
                             ", errors = " & slot.ErrorCount & ", watchdog restarts = " & slot.RestartCount & Environment.NewLine)
            Next
            StartMonitorEngine()
        End Sub

        ' Countdown cell: seconds to the next pass, "working...", plus error / restart counters when non-zero.
        Private Sub RenderSlot(slot As MonitorSlot)
            Dim grid As DataGridView = If(slot.Kind = SlotKindFolder, dataGridView1, dataGridView2)
            Dim col As Integer = If(slot.Kind = SlotKindFolder, 4, 3)
            If grid Is Nothing OrElse grid.IsDisposed OrElse Not grid.IsHandleCreated OrElse slot.RowIndex < 0 OrElse
               slot.RowIndex >= grid.RowCount OrElse col >= grid.ColumnCount Then Return

            Dim text As String
            Select Case slot.State
                Case SlotStateWorking
                    text = "working..."
                Case SlotStateWaiting
                    Dim secs As Long = (Interlocked.Read(slot.NextRunUtcTicks) - DateTime.UtcNow.Ticks) \ TimeSpan.TicksPerSecond
                    If secs < 0 Then secs = 0
                    text = secs.ToString()
                Case Else
                    text = ""
            End Select
            If slot.ErrorCount > 0 OrElse slot.RestartCount > 0 Then
                text = text & "  [err " & slot.ErrorCount & " / restart " & slot.RestartCount & "]"
            End If

            Dim cell As DataGridViewCell = grid.Rows(slot.RowIndex).Cells(col)
            Dim current As String = If(cell.Value Is Nothing, "", cell.Value.ToString())
            If current <> text Then cell.Value = text
        End Sub

        ' Restarts a slot whose worker has ended (at most once every MinRestartIntervalSeconds).
        Private Sub WatchdogSlot(slot As MonitorSlot)
            If monitorCts Is Nothing OrElse monitorCts.IsCancellationRequested Then Return
            Dim worker As Task = slot.Worker
            If (worker Is Nothing OrElse worker.IsCompleted) AndAlso
               Not ((DateTime.UtcNow - slot.LastRestartUtc).TotalSeconds < MinRestartIntervalSeconds) Then
                slot.LastRestartUtc = DateTime.UtcNow
                slot.RestartCount += 1
                Dim status As String = If(worker Is Nothing, "missing", worker.Status.ToString())
                SafeWriteLog(SlotLogPath(slot), Stamp() & "WATCHDOG : worker for " & slot.Name & " ended unexpectedly (status=" &
                             status & "), restarting. Restart count = " & slot.RestartCount & Environment.NewLine)
                If worker IsNot Nothing AndAlso worker.IsFaulted AndAlso worker.Exception IsNot Nothing Then
                    SafeWriteLog(SlotLogPath(slot), Stamp() & "WATCHDOG : fault was : " & worker.Exception.ToString() & Environment.NewLine)
                End If
                StartSlotWorker(slot)
            End If
        End Sub

        Private Sub TuneCountdownColumns()
            Try
                If dataGridView1 IsNot Nothing AndAlso dataGridView1.ColumnCount > 4 Then
                    dataGridView1.Columns(4).AutoSizeMode = DataGridViewAutoSizeColumnMode.None
                    dataGridView1.Columns(4).Width = 190
                End If
                If dataGridView2 IsNot Nothing AndAlso dataGridView2.ColumnCount > 3 Then
                    dataGridView2.Columns(3).AutoSizeMode = DataGridViewAutoSizeColumnMode.None
                    dataGridView2.Columns(3).Width = 190
                End If
            Catch ex As Exception
            End Try
        End Sub

        Private Sub ClearCountdownCells()
            Try
                If dataGridView1 IsNot Nothing AndAlso Not dataGridView1.IsDisposed AndAlso dataGridView1.ColumnCount > 4 Then
                    For i As Integer = 0 To dataGridView1.RowCount - 1
                        dataGridView1.Rows(i).Cells(4).Value = ""
                    Next
                End If
                If dataGridView2 IsNot Nothing AndAlso Not dataGridView2.IsDisposed AndAlso dataGridView2.ColumnCount > 3 Then
                    For j As Integer = 0 To dataGridView2.RowCount - 1
                        dataGridView2.Rows(j).Cells(3).Value = ""
                    Next
                End If
            Catch ex As Exception
            End Try
        End Sub

        Private Shared Function Stamp() As String
            Return DateAndTime.Now.ToString("yyyyMMdd HH:mm:ss") & " : "
        End Function

        ' Logging must never stop a worker.
        Private Sub SafeWriteLog(file As String, content As String)
            Try
                WriteLog(file, content)
            Catch ex As Exception
            End Try
        End Sub
    End Class
End Namespace
