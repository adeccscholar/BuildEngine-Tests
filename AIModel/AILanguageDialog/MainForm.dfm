object MainForm: TMainForm
  Caption = 'adecc AI Language Dialog'
  ClientWidth = 1000
  ClientHeight = 700
  object Settings: TPanel
    Align = alTop
    Height = 110
    object Endpoint: TEdit
      Left = 8
      Top = 8
      Width = 400
      Text = 'http://127.0.0.1:18081'
      TextHint = 'Service URL'
    end
    object SystemPrompt: TEdit
      Left = 8
      Top = 40
      Width = 800
      Text = 'You are a technical assistant.'
      TextHint = 'System prompt'
    end
    object Temperature: TEdit
      Left = 8
      Top = 72
      Width = 100
      Text = '0.0'
      TextHint = 'Temperature'
    end
    object MaxTokens: TEdit
      Left = 120
      Top = 72
      Width = 100
      Text = '512'
      TextHint = 'Max tokens'
    end
  end
  object InputPanel: TPanel
    Align = alBottom
    Height = 150
    object Request: TMemo
      Align = alTop
      Height = 105
      ScrollBars = ssVertical
    end
    object SendButton: TButton
      Left = 8
      Top = 112
      Caption = 'Send'
      OnClick = SendClick
    end
    object ClearButton: TButton
      Left = 90
      Top = 112
      Caption = 'Clear'
      OnClick = ClearClick
    end
  end
  object Conversation: TMemo
    Align = alClient
    ReadOnly = True
    ScrollBars = ssVertical
  end
  object Timer: TTimer
    Interval = 100
    OnTimer = TimerTick
  end
end
