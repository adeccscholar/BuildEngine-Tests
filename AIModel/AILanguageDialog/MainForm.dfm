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
    object Thinking: TCheckBox
      Left = 240
      Top = 72
      Width = 200
      Caption = 'Thinking (Qwen3)'
      Checked = True
      State = cbChecked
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
      Width = 110
      Caption = 'Clear Output'
      OnClick = ClearClick
    end
    object NewConversationButton: TButton
      Left = 210
      Top = 112
      Width = 140
      Caption = 'New Conversation'
      OnClick = NewConversationClick
    end
  end
  object Conversation: TMemo
    Align = alClient
    ReadOnly = True
    WordWrap = True
    ScrollBars = ssVertical
  end
  object Timer: TTimer
    Interval = 100
    OnTimer = TimerTick
  end
end
