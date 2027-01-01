object MainForm: TMainForm
  Caption = 'adecc AI Service Manager'
  ClientWidth = 1000
  ClientHeight = 650
  object Log: TMemo
    Align = alBottom
    Height = 220
    ReadOnly = True
    ScrollBars = ssBoth
  end
  object Pages: TPageControl
    Align = alClient
    ActivePage = ModelPage
    object ModelPage: TTabSheet
      Caption = 'Models'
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
    end
    object KnowledgePage: TTabSheet
      Caption = 'Knowledge'
      object KnowledgeInitialize: TButton
        Align = alTop
        Height = 32
        Caption = 'Initialize knowledge directories'
        OnClick = KnowledgeInitializeClick
      end
      object KnowledgeRefresh: TButton
        Align = alTop
        Height = 32
        Caption = 'Refresh corpus inventory'
        OnClick = KnowledgeRefreshClick
      end
      object KnowledgeImport: TButton
        Align = alTop
        Height = 32
        Caption = 'Validate and import selected ZIP'
        OnClick = KnowledgeImportClick
      end
      object KnowledgeCancel: TButton
        Align = alTop
        Height = 32
        Caption = 'Cancel corpus import'
        OnClick = KnowledgeCancelClick
      end
      object KnowledgeActivate: TButton
        Align = alTop
        Height = 32
        Caption = 'Activate imported corpus'
        OnClick = KnowledgeActivateClick
      end
      object KnowledgeQuery: TEdit
        Align = alBottom
      end
      object KnowledgeSearch: TButton
        Align = alBottom
        Caption = 'Search selected corpus'
        OnClick = KnowledgeSearchClick
      end
      object KnowledgeResults: TMemo
        Align = alBottom
        Height = 120
        ReadOnly = True
        ScrollBars = ssVertical
      end
      object Corpora: TListView
        Align = alClient
        ViewStyle = vsReport
        ReadOnly = True
        RowSelect = True
        Columns = <
          item
            Caption = 'Corpus'
            Width = 260
          end
          item
            Caption = 'Format'
            Width = 100
          end
          item
            Caption = 'Status'
            Width = 200
          end
          item
            Caption = 'Path'
            Width = 400
          end>
      end
    end
    object TrainingPage: TTabSheet
      Caption = 'Training'
      object TrainingStatus: TMemo
        Align = alClient
        ReadOnly = True
        Lines.Strings = (
          'Training runtime not qualified.'
          'Corpus import, dataset approval and evaluation are prerequisites.'
          'No training job is enabled.')
      end
    end
  end
  object Timer: TTimer
    Interval = 250
    OnTimer = TimerTick
  end
end
