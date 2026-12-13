using System;
using System.Windows;
using System.Windows.Threading;

namespace ChaosConfig
{
	public partial class App : Application
	{
		protected override void OnStartup(StartupEventArgs a_args)
		{
			base.OnStartup(a_args);
			DispatcherUnhandledException += OnUnhandledException;
			var window = new MainWindow(a_args.Args);
			MainWindow = window;
			window.Show();
		}

		static void OnUnhandledException(object a_sender, DispatcherUnhandledExceptionEventArgs a_args)
		{
			MessageBox.Show(Core.Loc.F("App.Error", a_args.Exception.Message), Core.Loc.T("Window.Title"), MessageBoxButton.OK, MessageBoxImage.Error);
			a_args.Handled = true;
		}
	}
}
