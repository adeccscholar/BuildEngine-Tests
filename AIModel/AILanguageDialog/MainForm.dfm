object MainForm: TMainForm
  Caption = 'adecc AI Language Dialog'
  ClientWidth = 1000
  ClientHeight = 700
  object Settings: TPanel
    Align = alTop
    Height = 130
    object EndpointLabel: TLabel
      Left = 8
      Top = 12
      Caption = 'Service URL'
      FocusControl = Endpoint
    end
    object Endpoint: TEdit
      Left = 136
      Top = 8
      Width = 400
      Text = 'http://127.0.0.1:18081'
      TextHint = 'Service URL'
    end
    object SystemPromptLabel: TLabel
      Left = 8
      Top = 44
      Caption = 'System prompt'
      FocusControl = SystemPrompt
    end
    object SystemPrompt: TEdit
      Left = 136
      Top = 40
      Width = 800
      Anchors = [akLeft, akTop, akRight]
      Text = 'You are a technical assistant.'
      TextHint = 'System prompt'
    end
    object TemperatureLabel: TLabel
      Left = 8
      Top = 76
      Caption = 'Temperature'
      FocusControl = Temperature
    end
    object Temperature: TEdit
      Left = 136
      Top = 72
      Width = 100
      Text = '0.0'
      TextHint = 'Temperature'
    end
    object MaxTokensLabel: TLabel
      Left = 260
      Top = 76
      Caption = 'Max tokens'
      FocusControl = MaxTokens
    end
    object MaxTokens: TEdit
      Left = 350
      Top = 72
      Width = 100
      Text = '512'
      TextHint = 'Max tokens'
    end
    object Thinking: TCheckBox
      Left = 470
      Top = 72
      Width = 200
      Caption = 'Thinking (Qwen3)'
      Checked = True
      State = cbChecked
    end
    object MarkdownView: TCheckBox
      Left = 700
      Top = 72
      Width = 180
      Caption = 'Formatted Markdown'
      Checked = True
      State = cbChecked
      OnClick = MarkdownViewClick
    end
  end
  object InputPanel: TPanel
    Align = alBottom
    Height = 174
    object RequestLabel: TLabel
      Align = alTop
      Caption = 'Request'
      FocusControl = Request
    end
    object Request: TMemo
      Align = alTop
      Height = 105
      ScrollBars = ssVertical
    end
    object SendButton: TButton
      Left = 8
      Top = 136
      Caption = 'Send'
      OnClick = SendClick
    end
    object ClearButton: TButton
      Left = 90
      Top = 136
      Width = 110
      Caption = 'Clear Output'
      OnClick = ClearClick
    end
    object NewConversationButton: TButton
      Left = 210
      Top = 136
      Width = 140
      Caption = 'New Conversation'
      OnClick = NewConversationClick
    end
  end
  object ConversationLabel: TLabel
    Align = alTop
    Caption = 'Conversation / output'
    FocusControl = Conversation
  end
  object Conversation: TMemo
    Align = alClient
    Visible = False
    ReadOnly = True
    WordWrap = True
    ScrollBars = ssVertical
  end
  object RenderedConversation: TEdgeBrowser
    Align = alClient
  end
  object Timer: TTimer
    Interval = 100
    OnTimer = TimerTick
  end
end
