object MainForm: TMainForm
  Caption = 'adecc AI Service Manager'
  ClientWidth = 1000
  ClientHeight = 650
  object Toolbar: TPanel
    Align = alTop
    Height = 48
    object RefreshButton: TButton
      Left = 8
      Top = 10
      Caption = 'Refresh'
      OnClick = RefreshClick
    end
    object InstallButton: TButton
      Left = 90
      Top = 10
      Caption = 'Install'
      OnClick = InstallClick
    end
    object VerifyButton: TButton
      Left = 172
      Top = 10
      Caption = 'Verify'
      OnClick = VerifyClick
    end
    object StartButton: TButton
      Left = 254
      Top = 10
      Caption = 'Start'
      Enabled = False
      OnClick = StartClick
    end
    object StopButton: TButton
      Left = 336
      Top = 10
      Caption = 'Stop job'
      OnClick = StopClick
    end
  end
  object Log: TMemo
    Align = alBottom
    Height = 220
    ReadOnly = True
    ScrollBars = ssBoth
  end
  object Models: TListView
    Align = alClient
    ViewStyle = vsReport
    ReadOnly = True
    RowSelect = True
    Columns = <
      item
        Caption = 'Model'
        Width = 300
      end
      item
        Caption = 'Download'
        Width = 110
      end
      item
        Caption = 'Runtime'
        Width = 110
      end
      item
        Caption = 'Installation'
        Width = 180
      end
      item
        Caption = 'Job'
        Width = 100
      end>
  end
  object Timer: TTimer
    Interval = 250
    OnTimer = TimerTick
  end
end
