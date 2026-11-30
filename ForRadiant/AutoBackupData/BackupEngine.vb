' Recovered 2026-11-30 by decompiling the committed ForRadiant\bin\Debug\AutoBackupData\AutoBackupData.exe
' (build of 2026-09-30). The original BackupEngine.vb was added to AutoBackupData.vbproj in commit 911e84ca
' but the file itself was never committed. Logic is reproduced from the IL; original comments and local
' variable names are lost.
'
' The backup engine: one FileSystemWatcher per rule feeds a debounced pending map; a dispatcher moves due
' keys into a bounded queue; copy workers copy files; a sweeper periodically re-checks every rule; a UI
' timer runs the watchdog (recreates dead watchers and threads) and renders the status line; log lines are
' queued and flushed to disk by their own thread.
Imports System
Imports System.Collections.Concurrent
Imports System.Collections.Generic
Imports System.Diagnostics
Imports System.IO
Imports System.Linq
Imports System.Text
Imports System.Threading
Imports System.Threading.Tasks
Imports System.Windows.Forms
Imports Microsoft.VisualBasic
Imports Microsoft.VisualBasic.CompilerServices

Partial Public Class MainForm

    Friend Class BackupRule
        Public Source As String = ""
        Public Destinations As String() = New String() {}
        Public ExcludePathPrefixes As New List(Of String)()
        Public ExcludeFolderNames As New List(Of String)()
        Public ExcludeFilePatterns As New List(Of String)()
        Public Watcher As FileSystemWatcher
        Public WatcherRestarts As Long
        Public LastWatcherError As String = ""
        Public LastRestartUtc As DateTime = DateTime.MinValue
        Public SweepPending As Integer
    End Class

    Private Const BkDebounceMs As Integer = 750
    Private Const BkQueueCapacity As Integer = 20000
    Private Const BkCopyWorkerCount As Integer = 4
    Private Const BkReadyAttempts As Integer = 3
    Private Const BkReadyDelayMs As Integer = 200
    Private Const BkCopyRetries As Integer = 3
    Private Const BkSweepIntervalMinutes As Integer = 30
    Private Const BkWatcherBufferBytes As Integer = 65536
    Private Const BkMinRestartIntervalSeconds As Integer = 5
    Private Const BkTagFile As String = "F:"   ' key prefix: a single file
    Private Const BkTagTree As String = "T:"   ' key prefix: a path that may be a folder tree

    Private bkRules As New List(Of BackupRule)()
    Private bkPending As New ConcurrentDictionary(Of String, Long)(StringComparer.OrdinalIgnoreCase)
    Private bkQueue As BlockingCollection(Of String)
    Private bkCts As CancellationTokenSource
    Private bkRunning As Boolean
    Private bkDispatcher As Task
    Private bkCopyWorkers As New List(Of Task)()
    Private bkSweeper As Task
    Private bkLogWorker As Task
    Private bkLastEngineRestartUtc As DateTime = DateTime.MinValue
    Private bkLogQueue As New ConcurrentQueue(Of String)()
    Private bkLogDir As String = ""
    Protected WithEvents bkUiTimer As System.Windows.Forms.Timer
    Private bkCopied As Long
    Private bkSkipped As Long
    Private bkErrors As Long
    Private bkDeferred As Long
    Private bkSweepCount As Long
    Private bkEngineRestarts As Long
    Private bkLastSweepUtc As DateTime = DateTime.MinValue

    Friend Sub StartBackupEngine()
        StopBackupEngine()
        bkLogDir = ResolveBackupLogDir()
        bkRules = BuildBackupRules()
        bkQueue = New BlockingCollection(Of String)(New ConcurrentQueue(Of String)(), BkQueueCapacity)
        bkCts = New CancellationTokenSource()
        bkRunning = True
        Dim token As CancellationToken = bkCts.Token

        bkLogWorker = BkStartThread(Sub() BkLogLoop(token), token)
        bkDispatcher = BkStartThread(Sub() BkDispatcherLoop(token), token)
        bkCopyWorkers = New List(Of Task)()
        For i As Integer = 1 To BkCopyWorkerCount
            bkCopyWorkers.Add(BkStartThread(Sub() BkCopyWorkerLoop(token), token))
        Next
        bkSweeper = BkStartThread(Sub() BkSweeperLoop(token), token)

        For Each rule As BackupRule In bkRules
            BkCreateWatcher(rule)
            Interlocked.Exchange(rule.SweepPending, 1)   ' initial sweep catches anything missed while stopped
        Next
        BkLog("Monitoring started - " & bkRules.Count & " rule(s), " & BkCopyWorkerCount & " copy workers.")

        If bkUiTimer Is Nothing Then
            bkUiTimer = New System.Windows.Forms.Timer()
            bkUiTimer.Interval = 1000
        End If
        bkUiTimer.Start()
    End Sub

    Friend Sub StopBackupEngine()
        If bkUiTimer IsNot Nothing Then bkUiTimer.Stop()
        Dim wasRunning As Boolean = bkRunning
        bkRunning = False

        For Each rule As BackupRule In bkRules
            BkDisposeWatcher(rule)
        Next
        If bkCts IsNot Nothing Then
            Try
                bkCts.Cancel()
            Catch ex As Exception
            End Try
        End If
        If bkQueue IsNot Nothing Then
            Try
                bkQueue.CompleteAdding()
            Catch ex As Exception
            End Try
        End If

        Dim threads As New List(Of Task)()
        If bkDispatcher IsNot Nothing Then threads.Add(bkDispatcher)
        If bkSweeper IsNot Nothing Then threads.Add(bkSweeper)
        threads.AddRange(bkCopyWorkers)
        Dim sw As Stopwatch = Stopwatch.StartNew()
        While sw.ElapsedMilliseconds < 2000 AndAlso threads.Any(Function(t) t IsNot Nothing AndAlso Not t.IsCompleted)
            Thread.Sleep(50)
        End While
        sw.Stop()

        If wasRunning Then BkLog("Monitoring stopped.")
        BkFlushLogQueue()

        ' observe faulted tasks so their exceptions are not reported as unobserved
        threads.Add(bkLogWorker)
        For Each t As Task In threads
            If t IsNot Nothing AndAlso t.IsFaulted Then
                Dim ignored As AggregateException = t.Exception
            End If
        Next

        bkDispatcher = Nothing
        bkSweeper = Nothing
        bkLogWorker = Nothing
        bkCopyWorkers = New List(Of Task)()
        If bkQueue IsNot Nothing Then
            Try
                bkQueue.Dispose()
            Catch ex As Exception
            End Try
            bkQueue = Nothing
        End If
        If bkCts IsNot Nothing Then
            Try
                bkCts.Dispose()
            Catch ex As Exception
            End Try
            bkCts = Nothing
        End If
        bkPending.Clear()
        bkRules = New List(Of BackupRule)()
    End Sub

    Private Function BkStartThread(body As Action, token As CancellationToken) As Task
        Return Task.Factory.StartNew(body, token, TaskCreationOptions.LongRunning, TaskScheduler.Default)
    End Function

    ' Grid columns: 0 source, 1 destinations, 2 exclude paths, 3 exclude folder names, 4 exclude file patterns
    Private Function BuildBackupRules() As List(Of BackupRule)
        Dim rules As New List(Of BackupRule)()
        If dataGridView1 Is Nothing Then Return rules

        For Each row As DataGridViewRow In dataGridView1.Rows
            If row.IsNewRow Then Continue For
            Dim source As String = BkCell(row, 0)
            If String.IsNullOrWhiteSpace(source) Then Continue For
            Dim dests As String() = BkSplitList(BkCell(row, 1))
            If dests.Length = 0 Then Continue For

            Dim rule As New BackupRule()
            rule.Source = BkNormalise(source)
            rule.Destinations = dests.Select(Function(d) BkNormalise(d)).ToArray()
            For Each p As String In BkSplitList(BkCell(row, 2))
                rule.ExcludePathPrefixes.Add(BkNormalise(p))
            Next
            For Each f As String In BkSplitList(BkCell(row, 3))
                rule.ExcludeFolderNames.Add(f)
            Next
            For Each pat As String In BkSplitList(BkCell(row, 4))
                rule.ExcludeFilePatterns.Add(pat.ToLowerInvariant())
            Next
            rules.Add(rule)
        Next
        Return rules
    End Function

    Private Shared Function BkCell(row As DataGridViewRow, index As Integer) As String
        Try
            If index >= row.Cells.Count Then Return ""
            Dim v As Object = row.Cells(index).Value
            Return If(v IsNot Nothing, v.ToString(), "")
        Catch ex As Exception
            Return ""
        End Try
    End Function

    Private Shared Function BkSplitList(raw As String) As String()
        If String.IsNullOrWhiteSpace(raw) Then Return New String() {}
        Return raw.Split(","c).Select(Function(s) s.Trim()).Where(Function(s) Not String.IsNullOrEmpty(s)).ToArray()
    End Function

    Private Shared Function BkNormalise(path As String) As String
        If path Is Nothing Then Return ""
        Return path.Trim().TrimEnd("\"c)
    End Function

    ' Log folder from the settings text box; falls back to <appdir>\log.
    Private Function ResolveBackupLogDir() As String
        Dim configured As String = ""
        Try
            configured = txtLogpath.Text
        Catch ex As Exception
        End Try
        If Not String.IsNullOrWhiteSpace(configured) Then
            Try
                If Not Directory.Exists(configured) Then Directory.CreateDirectory(configured)
                If Directory.Exists(configured) Then Return configured
            Catch ex As Exception
            End Try
        End If
        Dim fallback As String = Path.Combine(appdir, "log")
        Try
            If Not Directory.Exists(fallback) Then Directory.CreateDirectory(fallback)
        Catch ex As Exception
        End Try
        Return fallback
    End Function

    Private Sub BkCreateWatcher(rule As BackupRule)
        BkDisposeWatcher(rule)
        If Not Directory.Exists(rule.Source) Then
            rule.LastWatcherError = "source folder not found"
            Return
        End If
        Try
            Dim w As New FileSystemWatcher(rule.Source)
            w.IncludeSubdirectories = True
            w.NotifyFilter = NotifyFilters.FileName Or NotifyFilters.DirectoryName Or NotifyFilters.LastWrite
            w.InternalBufferSize = BkWatcherBufferBytes
            AddHandler w.Created, AddressOf BkOnCreated
            AddHandler w.Changed, AddressOf BkOnChanged
            AddHandler w.Renamed, AddressOf BkOnRenamed
            AddHandler w.Error, AddressOf BkOnWatcherError
            w.EnableRaisingEvents = True
            rule.Watcher = w
            rule.LastWatcherError = ""
        Catch ex As Exception
            rule.LastWatcherError = ex.Message
            BkLog("ERROR creating watcher for " & rule.Source & " : " & ex.Message)
        End Try
    End Sub

    Private Sub BkDisposeWatcher(rule As BackupRule)
        Dim w As FileSystemWatcher = rule.Watcher
        rule.Watcher = Nothing
        If w Is Nothing Then Return
        Try
            w.EnableRaisingEvents = False
            RemoveHandler w.Created, AddressOf BkOnCreated
            RemoveHandler w.Changed, AddressOf BkOnChanged
            RemoveHandler w.Renamed, AddressOf BkOnRenamed
            RemoveHandler w.Error, AddressOf BkOnWatcherError
            w.Dispose()
        Catch ex As Exception
        End Try
    End Sub

    Private Sub BkOnCreated(sender As Object, e As FileSystemEventArgs)
        BkEnqueue(BkTagTree & e.FullPath, BkDebounceMs)
    End Sub

    Private Sub BkOnChanged(sender As Object, e As FileSystemEventArgs)
        BkEnqueue(BkTagFile & e.FullPath, BkDebounceMs)
    End Sub

    Private Sub BkOnRenamed(sender As Object, e As RenamedEventArgs)
        BkEnqueue(BkTagTree & e.FullPath, BkDebounceMs)
    End Sub

    ' Buffer overflow or a lost share: disable the watcher, let the watchdog recreate it and sweep the rule.
    Private Sub BkOnWatcherError(sender As Object, e As ErrorEventArgs)
        Dim rule As BackupRule = Nothing
        Try
            rule = bkRules.FirstOrDefault(Function(r) r.Watcher Is sender)
        Catch ex As Exception
        End Try
        Dim msg As String = "unknown"
        Try
            msg = e.GetException().Message
        Catch ex As Exception
        End Try
        If rule Is Nothing Then
            BkLog("WATCHER ERROR (unmatched) : " & msg)
            Return
        End If
        rule.LastWatcherError = msg
        BkLog("WATCHER ERROR on " & rule.Source & " : " & msg & " - events were lost, watchdog will recreate the watcher and run a sweep.")
        Try
            If rule.Watcher IsNot Nothing Then rule.Watcher.EnableRaisingEvents = False
        Catch ex As Exception
        End Try
        Interlocked.Exchange(rule.SweepPending, 1)
    End Sub

    ' Debounce: (re)schedules the key; the dispatcher releases it once its due time has passed.
    Private Sub BkEnqueue(key As String, delayMs As Integer)
        If Not bkRunning Then Return
        Dim due As Long = DateTime.UtcNow.AddMilliseconds(delayMs).Ticks
        bkPending.AddOrUpdate(key, due, Function(k, existing) due)
    End Sub

    Private Sub BkDispatcherLoop(token As CancellationToken)
        While Not token.IsCancellationRequested
            Try
                Dim now As Long = DateTime.UtcNow.Ticks
                For Each kv As KeyValuePair(Of String, Long) In bkPending.ToArray()
                    If token.IsCancellationRequested Then Return
                    Dim removed As Long
                    If kv.Value <= now AndAlso bkPending.TryRemove(kv.Key, removed) Then
                        Dim added As Boolean = False
                        Try
                            added = bkQueue.TryAdd(kv.Key)
                        Catch ex As Exception
                        End Try
                        If Not added Then
                            ' queue full: try again later
                            Interlocked.Increment(bkDeferred)
                            BkEnqueue(kv.Key, 5000)
                        End If
                    End If
                Next
            Catch ex As OperationCanceledException
                Exit While
            Catch ex As Exception
                BkLog("DISPATCHER error : " & ex.Message)
            End Try
            If token.WaitHandle.WaitOne(200) Then Exit While
        End While
    End Sub

    Private Sub BkCopyWorkerLoop(token As CancellationToken)
        Try
            For Each key As String In bkQueue.GetConsumingEnumerable(token)
                If token.IsCancellationRequested Then Exit For
                Try
                    BkHandleKey(key)
                Catch ex As Exception
                    Interlocked.Increment(bkErrors)
                    BkLog("WORKER error on " & key & " : " & ex.Message)
                End Try
            Next
        Catch ex As OperationCanceledException
        Catch ex As ObjectDisposedException
        Catch ex As InvalidOperationException
        Catch ex As Exception
            BkLog("WORKER loop ended : " & ex.ToString())
        End Try
    End Sub

    Private Sub BkHandleKey(key As String)
        If key Is Nothing OrElse key.Length < 3 Then Return
        Dim isTree As Boolean = key.StartsWith(BkTagTree, StringComparison.Ordinal)
        Dim fullPath As String = key.Substring(2)
        If String.IsNullOrWhiteSpace(fullPath) Then Return

        Dim isDir As Boolean = False
        Dim isFile As Boolean = False
        Try
            isDir = Directory.Exists(fullPath)
            If Not isDir Then isFile = File.Exists(fullPath)
        Catch ex As Exception
            Return
        End Try
        If (Not isDir AndAlso Not isFile) OrElse (isDir AndAlso Not isTree) Then Return

        For Each rule As BackupRule In bkRules
            If Not BkIsUnder(rule.Source, fullPath) OrElse BkIsExcluded(rule, fullPath, isDir) Then Continue For
            If isDir Then
                BkEnqueueTree(rule, fullPath)
                Continue For
            End If
            Dim rel As String = BkRelative(rule.Source, fullPath)
            For Each dest As String In rule.Destinations
                BkCopyOne(rule, fullPath, Path.Combine(dest, rel))
            Next
        Next
    End Sub

    ' A folder appeared or was renamed: queue every file below it.
    Private Sub BkEnqueueTree(rule As BackupRule, root As String)
        Dim stack As New Stack(Of String)()
        stack.Push(root)
        While stack.Count > 0
            Dim dir As String = stack.Pop()
            If BkIsExcluded(rule, dir, True) Then Continue While

            Dim files As String() = Nothing
            Try
                files = Directory.GetFiles(dir)
            Catch ex As Exception
                BkLog("Cannot list files in " & dir & ", skipped : " & ex.Message)
                Continue While
            End Try
            For Each f As String In files
                BkEnqueue(BkTagFile & f, 0)
            Next

            Dim subDirs As String() = Nothing
            Try
                subDirs = Directory.GetDirectories(dir)
            Catch ex As Exception
                BkLog("Cannot list subfolders in " & dir & ", skipped : " & ex.Message)
                Continue While
            End Try
            For Each d As String In subDirs
                stack.Push(d)
            Next
        End While
    End Sub

    Private Sub BkCopyOne(rule As BackupRule, sourcePath As String, destPath As String)
        Try
            Dim src As New FileInfo(sourcePath)
            If Not src.Exists Then Return
            Dim dst As New FileInfo(destPath)
            If dst.Exists AndAlso dst.Length = src.Length AndAlso
               Math.Abs((dst.LastWriteTimeUtc - src.LastWriteTimeUtc).TotalSeconds) <= 2.0 Then
                Interlocked.Increment(bkSkipped)
                Return
            End If
            If Not BkIsFileReady(sourcePath) Then
                ' still being written: retry later
                Interlocked.Increment(bkDeferred)
                BkEnqueue(BkTagFile & sourcePath, 3000)
                Return
            End If

            Dim destDir As String = Path.GetDirectoryName(destPath)
            If Not String.IsNullOrEmpty(destDir) AndAlso Not Directory.Exists(destDir) Then
                Directory.CreateDirectory(destDir)
            End If

            For attempt As Integer = 1 To BkCopyRetries
                Try
                    File.Copy(sourcePath, destPath, True)
                    Interlocked.Increment(bkCopied)
                    BkLog("Copied : " & sourcePath & " -> " & destPath)
                    Exit For
                Catch ex As IOException
                    If attempt >= BkCopyRetries Then Throw
                    Thread.Sleep(250 * attempt)
                End Try
            Next
        Catch ex As UnauthorizedAccessException
            Interlocked.Increment(bkErrors)
            BkLog("ERROR no permission : " & sourcePath & " -> " & destPath & " : " & ex.Message)
        Catch ex As DirectoryNotFoundException
            Interlocked.Increment(bkErrors)
            BkLog("ERROR destination unavailable : " & destPath & " : " & ex.Message)
        Catch ex As Exception
            Interlocked.Increment(bkErrors)
            BkLog("ERROR copying " & sourcePath & " -> " & destPath & " : " & ex.Message)
        End Try
    End Sub

    ' True when the file can be opened exclusively (the writer has finished).
    Private Function BkIsFileReady(path As String) As Boolean
        For attempt As Integer = 1 To BkReadyAttempts
            Try
                Using New FileStream(path, FileMode.Open, FileAccess.Read, FileShare.None)
                    Return True
                End Using
            Catch ex As IOException
                If attempt < BkReadyAttempts Then Thread.Sleep(BkReadyDelayMs)
            Catch ex As UnauthorizedAccessException
                Return False
            Catch ex As Exception
                Return False
            End Try
        Next
        Return False
    End Function

    Private Shared Function BkIsUnder(root As String, path As String) As Boolean
        If String.IsNullOrEmpty(root) OrElse String.IsNullOrEmpty(path) Then Return False
        If path.Equals(root, StringComparison.OrdinalIgnoreCase) Then Return True
        Return path.StartsWith(root & "\", StringComparison.OrdinalIgnoreCase)
    End Function

    Private Shared Function BkRelative(root As String, fullPath As String) As String
        If fullPath.Length <= root.Length Then Return Path.GetFileName(fullPath)
        Return fullPath.Substring(root.Length).TrimStart("\"c)
    End Function

    Private Shared Function BkIsExcluded(rule As BackupRule, fullPath As String, isDir As Boolean) As Boolean
        For Each prefix As String In rule.ExcludePathPrefixes
            If BkIsUnder(prefix, fullPath) Then Return True
        Next

        If rule.ExcludeFolderNames.Count > 0 Then
            Dim rel As String = BkRelative(rule.Source, fullPath)
            If rel.Length > 0 Then
                Dim parts As String() = rel.Split("\"c)
                ' a file's own name is not a folder name
                Dim last As Integer = If(isDir, parts.Length - 1, parts.Length - 2)
                For i As Integer = 0 To last
                    For Each name As String In rule.ExcludeFolderNames
                        If String.Equals(parts(i), name, StringComparison.OrdinalIgnoreCase) Then Return True
                    Next
                Next
            End If
        End If

        If Not isDir AndAlso rule.ExcludeFilePatterns.Count > 0 Then
            Dim fileName As String = Path.GetFileName(fullPath).ToLowerInvariant()
            For Each pattern As String In rule.ExcludeFilePatterns
                If pattern.IndexOf("*"c) >= 0 OrElse pattern.IndexOf("?"c) >= 0 Then
                    If LikeOperator.LikeString(fileName, pattern, CompareMethod.Binary) Then Return True
                ElseIf fileName.IndexOf(pattern, StringComparison.Ordinal) >= 0 Then
                    Return True
                End If
            Next
        End If
        Return False
    End Function

    ' Full re-check every BkSweepIntervalMinutes, or sooner for rules flagged SweepPending.
    Private Sub BkSweeperLoop(token As CancellationToken)
        While Not token.IsCancellationRequested
            Try
                Dim periodic As Boolean = (DateTime.UtcNow - bkLastSweepUtc).TotalMinutes >= BkSweepIntervalMinutes
                Dim anyPending As Boolean = bkRules.Any(Function(r) Interlocked.CompareExchange(r.SweepPending, 0, 0) = 1)
                If periodic OrElse anyPending Then
                    For Each rule As BackupRule In bkRules
                        If token.IsCancellationRequested Then Return
                        Dim pending As Boolean = Interlocked.Exchange(rule.SweepPending, 0) = 1
                        If periodic OrElse pending Then BkSweepRule(rule, token)
                    Next
                    bkLastSweepUtc = DateTime.UtcNow
                    Interlocked.Increment(bkSweepCount)
                End If
            Catch ex As OperationCanceledException
                Exit While
            Catch ex As Exception
                BkLog("SWEEP error : " & ex.ToString())
            End Try
            If token.WaitHandle.WaitOne(5000) Then Exit While
        End While
    End Sub

    Private Sub BkSweepRule(rule As BackupRule, token As CancellationToken)
        If Not Directory.Exists(rule.Source) Then
            BkLog("Sweep skipped, source not available : " & rule.Source)
            Return
        End If
        Dim checkedCount As Long = 0
        Dim repaired As Long = 0
        Dim sw As Stopwatch = Stopwatch.StartNew()
        Dim stack As New Stack(Of String)()
        stack.Push(rule.Source)

        While stack.Count > 0 AndAlso Not token.IsCancellationRequested
            Dim dir As String = stack.Pop()
            If BkIsExcluded(rule, dir, True) Then Continue While

            Dim files As String() = Nothing
            Try
                files = Directory.GetFiles(dir)
            Catch ex As Exception
                Continue While
            End Try
            For Each f As String In files
                If token.IsCancellationRequested Then Exit While
                checkedCount += 1
                If BkIsExcluded(rule, f, False) Then Continue For
                Dim rel As String = BkRelative(rule.Source, f)
                For Each dest As String In rule.Destinations
                    Dim destPath As String = Path.Combine(dest, rel)
                    If BkNeedsCopy(f, destPath) Then
                        repaired += 1
                        BkCopyOne(rule, f, destPath)
                    End If
                Next
            Next

            Dim subDirs As String() = Nothing
            Try
                subDirs = Directory.GetDirectories(dir)
            Catch ex As Exception
                Continue While
            End Try
            For Each d As String In subDirs
                stack.Push(d)
            Next
        End While
        sw.Stop()
        BkLog("Sweep " & rule.Source & " : " & checkedCount & " file(s) checked, " & repaired & " repaired, " & sw.ElapsedMilliseconds \ 1000 & "s.")
    End Sub

    Private Shared Function BkNeedsCopy(sourcePath As String, destPath As String) As Boolean
        Try
            Dim src As New FileInfo(sourcePath)
            If Not src.Exists Then Return False
            Dim dst As New FileInfo(destPath)
            Return Not dst.Exists OrElse dst.Length <> src.Length OrElse
                   Math.Abs((dst.LastWriteTimeUtc - src.LastWriteTimeUtc).TotalSeconds) > 2.0
        Catch ex As Exception
            Return False
        End Try
    End Function

    Private Sub bkUiTimer_Tick(sender As Object, e As EventArgs) Handles bkUiTimer.Tick
        If Not bkRunning Then Return
        Try
            BkWatchdog()
            BkRenderStatus()
        Catch ex As Exception
        End Try
    End Sub

    ' Recreates dead watchers (sweeping their rule) and restarts any engine thread that has ended.
    Private Sub BkWatchdog()
        If bkCts Is Nothing OrElse bkCts.IsCancellationRequested Then Return

        For Each rule As BackupRule In bkRules
            Dim dead As Boolean = False
            Try
                dead = rule.Watcher Is Nothing OrElse Not rule.Watcher.EnableRaisingEvents
            Catch ex As Exception
                dead = True
            End Try
            If dead AndAlso Directory.Exists(rule.Source) AndAlso
               Not ((DateTime.UtcNow - rule.LastRestartUtc).TotalSeconds < BkMinRestartIntervalSeconds) Then
                rule.LastRestartUtc = DateTime.UtcNow
                rule.WatcherRestarts += 1
                BkLog("WATCHDOG : recreating watcher for " & rule.Source & " (restart " & rule.WatcherRestarts &
                      ", last error: " & If(String.IsNullOrEmpty(rule.LastWatcherError), "none", rule.LastWatcherError) & ")")
                BkCreateWatcher(rule)
                Interlocked.Exchange(rule.SweepPending, 1)
            End If
        Next

        If (DateTime.UtcNow - bkLastEngineRestartUtc).TotalSeconds < BkMinRestartIntervalSeconds Then Return
        Dim token As CancellationToken = bkCts.Token

        If bkDispatcher Is Nothing OrElse bkDispatcher.IsCompleted Then
            BkRestartEngineThread("dispatcher", bkDispatcher)
            bkDispatcher = BkStartThread(Sub() BkDispatcherLoop(token), token)
        End If
        If bkSweeper Is Nothing OrElse bkSweeper.IsCompleted Then
            BkRestartEngineThread("sweeper", bkSweeper)
            bkSweeper = BkStartThread(Sub() BkSweeperLoop(token), token)
        End If
        If bkLogWorker Is Nothing OrElse bkLogWorker.IsCompleted Then
            bkLogWorker = BkStartThread(Sub() BkLogLoop(token), token)
        End If
        For i As Integer = 0 To bkCopyWorkers.Count - 1
            Dim t As Task = bkCopyWorkers(i)
            If t Is Nothing OrElse t.IsCompleted Then
                BkRestartEngineThread("copy worker " & i, t)
                bkCopyWorkers(i) = BkStartThread(Sub() BkCopyWorkerLoop(token), token)
            End If
        Next
    End Sub

    Private Sub BkRestartEngineThread(name As String, ended As Task)
        bkLastEngineRestartUtc = DateTime.UtcNow
        Interlocked.Increment(bkEngineRestarts)
        Dim status As String = If(ended Is Nothing, "missing", ended.Status.ToString())
        BkLog("WATCHDOG : " & name & " ended unexpectedly (status=" & status & "), restarting.")
        If ended IsNot Nothing AndAlso ended.IsFaulted AndAlso ended.Exception IsNot Nothing Then
            BkLog("WATCHDOG : fault was : " & ended.Exception.ToString())
        End If
    End Sub

    Private Sub BkRenderStatus()
        Dim pending As Integer = bkPending.Count
        Dim queued As Integer = 0
        Try
            If bkQueue IsNot Nothing Then queued = bkQueue.Count
        Catch ex As Exception
        End Try
        Dim alive As Integer = 0
        For Each rule As BackupRule In bkRules
            Try
                If rule.Watcher IsNot Nothing AndAlso rule.Watcher.EnableRaisingEvents Then alive += 1
            Catch ex As Exception
            End Try
        Next

        Dim sb As New StringBuilder()
        sb.Append("Status : Monitoring  |  watchers ")
        sb.Append(alive.ToString()).Append("/").Append(bkRules.Count.ToString())
        sb.Append("  |  queue ").Append((pending + queued).ToString())
        sb.Append("  |  copied ").Append(Interlocked.Read(bkCopied).ToString())
        sb.Append("  |  errors ").Append(Interlocked.Read(bkErrors).ToString())
        Dim restarts As Long = Interlocked.Read(bkEngineRestarts) + bkRules.Sum(Function(r) r.WatcherRestarts)
        If restarts > 0 Then sb.Append("  |  restarts ").Append(restarts.ToString())
        If bkLastSweepUtc <> DateTime.MinValue Then
            sb.Append("  |  last sweep ").Append(bkLastSweepUtc.ToLocalTime().ToString("HH:mm"))
        End If
        Dim text As String = sb.ToString()
        If lblMonitoringStatus.Text <> text Then lblMonitoringStatus.Text = text
    End Sub

    ' Thread-safe: callers only enqueue; BkLogLoop writes the file.
    Friend Sub BkLog(message As String)
        If message Is Nothing Then Return
        If bkLogQueue.Count > 100000 Then Return   ' disk unavailable for a long time: drop instead of growing forever
        bkLogQueue.Enqueue(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss") & " - " & message)
    End Sub

    Private Sub BkLogLoop(token As CancellationToken)
        While Not token.IsCancellationRequested
            Try
                BkFlushLogQueue()
            Catch ex As Exception
            End Try
            If token.WaitHandle.WaitOne(500) Then Exit While
        End While
        Try
            BkFlushLogQueue()
        Catch ex As Exception
        End Try
    End Sub

    Private Sub BkFlushLogQueue()
        If bkLogQueue.IsEmpty Then Return
        Dim sb As New StringBuilder()
        Dim line As String = Nothing
        Dim count As Integer = 0
        While count < 5000
            If Not bkLogQueue.TryDequeue(line) Then Exit While
            sb.AppendLine(line)
            count += 1
        End While
        If count = 0 Then Return

        Dim dir As String = If(String.IsNullOrEmpty(bkLogDir), Path.Combine(appdir, "log"), bkLogDir)
        Dim file As String = Path.Combine(dir, "autobackuplog_" & DateTime.Now.ToString("yyyyMMdd") & ".txt")
        For attempt As Integer = 1 To 5
            Try
                If Not Directory.Exists(dir) Then Directory.CreateDirectory(dir)
                IO.File.AppendAllText(file, sb.ToString())
                Return
            Catch ex As Exception
                Thread.Sleep(200)
            End Try
        Next
        Debug.WriteLine("AutoBackupData: dropped " & count & " log line(s).")
    End Sub
End Class
