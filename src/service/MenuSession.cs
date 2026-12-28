using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Security.Cryptography;
using System.Globalization;
class MenuSession{
 static readonly string Root=AppDomain.CurrentDomain.BaseDirectory.TrimEnd(Path.DirectorySeparatorChar);
 static readonly string Game=Path.GetFullPath(Path.Combine(Root,@"..\..\..\..\Ace7Game.exe"));
 static readonly string Profile=Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
 static readonly string Saves=Path.Combine(Profile,@"BANDAI NAMCO Entertainment\ACE COMBAT 7\SaveGames");
 static readonly string Backups=Path.Combine(Profile,@"AC7SoloTDM\backups");
 static void Require(bool ok,string why){if(!ok)throw new InvalidOperationException(why);}
 static void Plain(string f){Require((File.GetAttributes(f)&FileAttributes.ReparsePoint)==0,"Unexpected link");}
 static void Log(string s){File.AppendAllText("local-service.log",DateTime.Now.ToString("s")+" "+s+Environment.NewLine);}
 static string Hash(string p){
   Plain(p);using(var f=File.OpenRead(p))using(var sha=SHA256.Create()){
     Require(f.Length>0,"Empty file");return BitConverter.ToString(sha.ComputeHash(f)).Replace("-","");
   }
 }
 static string Save(){
   return Directory.GetDirectories(Saves).Select(d=>Path.Combine(d,"ACE7Save.sav")).Where(File.Exists).Single();
 }
 static void Backup(){
   var source=Save();
   string sha=Hash(source);
   string tag=DateTime.Now.ToString("yyyyMMdd-HHmmss-fff",CultureInfo.InvariantCulture);
   Directory.CreateDirectory(Backups);
   string b=Path.Combine(Backups,"pre-sortie445-"+tag);
   Plain(Path.GetDirectoryName(b)); Directory.CreateDirectory(b); Plain(b);
   string dest=Path.Combine(b,"ACE7Save.sav");
   File.Copy(source,dest);
   Require(Hash(dest)==sha && Hash(source)==sha,"Unstable save");
   foreach(var f in new[]{"round.ini","roster.ini"}){Plain(f);File.Copy(f,Path.Combine(b,f));}
   Log("SAVE_VERIFIED "+b+" "+sha);
 }
 static void Archive(){
   string outdir="match-"+DateTime.Now.ToString("yyyyMMdd-HHmmss-fff",CultureInfo.InvariantCulture);
   foreach(var f in "session.tsv wing-menu.tsv wing-meta.tsv wing-view.tsv wing.tsv menu-state.tsv room.tsv readback.tsv save-queue.tsv plan.tsv sorties.tsv exception.bin flight-errors.bin history-read.tmp local-gi.tmp transfer.tmp title.tsv title.tmp local.txt".Split(' ')){
     if(!File.Exists(f))continue;
     Plain(f);Directory.CreateDirectory(outdir);Plain(outdir);
     File.Move(f,Path.Combine(outdir,f));
   }
   Log("ARCHIVE "+outdir);
 }
 static void Result(string file,string state){
   string tmp=file+"."+Process.GetCurrentProcess().Id+".new";
   using(var s=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write)){
     byte[] b=Encoding.ASCII.GetBytes(state);s.Write(b,0,b.Length);s.Flush(true);
   }
   File.Move(tmp,file);
 }
 static void Config(){
   foreach(string f in new[]{"roster.ini","round.ini"}){
     Plain(f);Plain(f+".pending");
     Require(new FileInfo(f+".pending").Length<=900,"Bad menu file");
   }
   foreach(string f in new[]{"roster.ini","round.ini"})File.Replace(f+".pending",f,null);
 }
 [System.Runtime.InteropServices.DllImport("kernel32.dll",SetLastError=true)]
 static extern bool GetExitCodeProcess(IntPtr handle,out uint status);
 [STAThread] static int Main(string[] args){
   Directory.SetCurrentDirectory(Root);
   try{
     Plain(Root);
     Require(args.Length==2,"Bad arguments");
     using(var game=Process.GetProcessById(int.Parse(args[1]))){
       Require(string.Equals(game.MainModule.FileName,Game,StringComparison.OrdinalIgnoreCase),"Wrong game");
       if(args[0]=="checkpoint"){
         Backup();Result("checkpoint.result","READY");return 0;
       }
       if(args[0]=="start"){
         Require(Hash(Game)=="C7DA97F5F8A807D4F1264ADBB074146FCFFE9BDC2FFA98791B822CD28E558F4F","Unsupported build");
         Backup();Config();Archive();
         Result("start.result","READY");return 0;
       }
       bool replay=args[0]=="again";
       Require(replay||args[0]=="home","Bad mode");
       string first=Hash(Save());Thread.Sleep(1800);
       Require(first==Hash(Save()),"Save still changing");
       if(replay)Config();
       IntPtr held=game.Handle;uint code;
       Result("handoff.result","READY");
       if(!game.WaitForExit(70000)||!GetExitCodeProcess(held,out code)||code!=0){Log("RESTART_CANCELLED");return 1;}
       Log("EXIT_CONFIRMED 0");
       // A child process can keep Steam's Running flag alive itself.
       // Wait for the confirmed zero exit and let Steam queue the relaunch.
       Thread.Sleep(6500);
       if(Process.GetProcessesByName("Ace7Game").Length!=0)return 0;
       Result(replay?"replay.once":"home.once",DateTimeOffset.UtcNow.ToUnixTimeSeconds().ToString());
       Log("STEAM_RETURN "+args[0]);
       Process.Start(new ProcessStartInfo("steam://rungameid/502500"){UseShellExecute=true});
     }
     return 0;
   }catch(Exception e){
     Log("FAILED "+e.Message);
     try{Result(args[0]=="checkpoint"?"checkpoint.result":args[0]=="start"?"start.result":"handoff.result","ERROR");}catch{}
     return 1;
   }
 }
}
