
//OpenSCADA module Archive.FSArch file: base.cpp
/***************************************************************************
 *   Copyright (C) 2003-2026 by Roman Savochenko, <roman@oscada.org>       *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; version 2 of the License.               *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <string.h>
#include <string>

#include <tsys.h>
#include <resalloc.h>
#include <tmess.h>

#include "base.h"

FSArch::ModArch *FSArch::mod;

extern "C"
{
#ifdef MOD_INCL
    TModule::SAt arh_FSArch_module( int n_mod )
#else
    TModule::SAt module( int n_mod )
#endif
    {
	if(n_mod == 0) return TModule::SAt(MOD_ID,MOD_TYPE,VER_TYPE);
	return TModule::SAt("");
    }

#ifdef MOD_INCL
    TModule *arh_FSArch_attach( const TModule::SAt &AtMod, const string &source )
#else
    TModule *attach( const TModule::SAt &AtMod, const string &source )
#endif
    {
	if(AtMod == TModule::SAt(MOD_ID,MOD_TYPE,VER_TYPE)) return new FSArch::ModArch(source);
	return NULL;
    }
}

using namespace FSArch;

//*************************************************
//* FSArch::ModArch                               *
//*************************************************
ModArch::ModArch( const string &name) : TTypeArchivator(MOD_ID), noArchLimit(false)
{
    mod = this;

    modInfoMainSet(MOD_NAME, MOD_TYPE, MOD_VER, AUTHORS, DESCRIPTION, LICENSE, name);
}

ModArch::~ModArch( )
{
    try { modStop(); } catch(...) { }
}

void ModArch::postEnable( int flag )
{
    TModule::postEnable(flag);

    if(flag&TCntrNode::NodeConnect) {
	//Add self DB-fields for archives
	owner().messE().fldAdd(new TFld("A_PRMS","Addon parameters",TFld::String,TFld::FullText,"10000"));
	owner().valE().fldAdd(new TFld("A_PRMS","Addon parameters",TFld::String,TFld::FullText,"10000"));

	//Pack files DB structure
	elPackfl.fldAdd(new TFld("FILE","File",TFld::String,TCfg::Key,"100"));
	elPackfl.fldAdd(new TFld("BEGIN","Begin",TFld::String,TFld::NoFlag,"20"));
	elPackfl.fldAdd(new TFld("END","End",TFld::String,TFld::NoFlag,"20"));
	elPackfl.fldAdd(new TFld("PRM1","Parameter 1",TFld::String,TFld::NoFlag,"20"));
	elPackfl.fldAdd(new TFld("PRM2","Parameter 2",TFld::String,TFld::NoFlag,"20"));
	elPackfl.fldAdd(new TFld("PRM3","Parameter 3",TFld::String,TFld::NoFlag,"20"));
    }
}

string ModArch::filesDB( )	{ return SYS->workDB()+"." MOD_ID "_Pack"; }

bool ModArch::filePack( const string &anm )	{ return (anm.size() > 3 && anm.substr(anm.size()-3,3) == ".gz"); }

string ModArch::packArch( const string &anm, bool replace )
{
    string rez_nm = anm + ".gz";

    //sighandler_t prevs = signal(SIGCHLD,SIG_DFL);
    int sysres = system((string("gzip -c \"")+anm+"\" > \""+rez_nm+"\"").c_str());
    //signal(SIGCHLD,prevs);
    if(sysres) {
	remove(rez_nm.c_str());
	if(!WIFEXITED(sysres)) throw TError(nodePath().c_str(), _("Error call the packing program!"));
	throw TError(nodePath().c_str(), _("Error compressing for '%s': %d!"), anm.c_str(), WEXITSTATUS(sysres));
    }
    if(replace) remove(anm.c_str());

    return rez_nm;
}

string ModArch::unPackArch( const string &anm, bool replace, bool removeOrigAtErr )
{
    string rez_nm = anm.substr(0, anm.size()-3);

    //sighandler_t prevs = signal(SIGCHLD,SIG_DFL);
    int sysres = system((string("gzip -cd \"")+anm+"\" > \""+rez_nm+"\"").c_str());
    //signal(SIGCHLD,prevs);
    if(sysres) {
	remove(rez_nm.c_str());
	if(removeOrigAtErr) remove(anm.c_str());
	if(!WIFEXITED(sysres)) throw TError(nodePath().c_str(), _("Error call the packing program!"));
	throw TError(nodePath().c_str(), _("Error decompressing for '%s': %d!"), anm.c_str(), WEXITSTATUS(sysres));
    }
    if(replace) remove(anm.c_str());

    return rez_nm;
}

string ModArch::optDescr( )
{
    return TSYS::strMess(_(
	"======================= Module <%s:%s> options =======================\n"
	"    --noArchLimit       Disable limit on number of files.\n"
	"                        Use for archive viewing mode, not for work.\n"
	"\n"), MOD_TYPE,MOD_ID);
}

//???? Remove with moving compression to the libz library
void ModArch::cntrCmdProc( XMLNode *opt )
{
    //Get page info
    if(opt->name() == "info") TTypeArchivator::cntrCmdProc(opt);

    //Process command to page
    string a_path = opt->attr("path");
    if((a_path == "/br/mess_" || a_path == "/arch/mess") && ctrChkNode(opt,"add",RWRWR_,"root",SARH_ID,SEC_WR))
    { opt->setAttr("id", messAdd(TSYS::strEncode(opt->attr("id"),TSYS::oscdID,"$"))); messAt(opt->attr("id")).at().setName(opt->text()); }
    else if((a_path == "/br/val_" || a_path == "/arch/val") && ctrChkNode(opt,"add",RWRWR_,"root",SARH_ID,SEC_WR))
    { opt->setAttr("id", valAdd(TSYS::strEncode(opt->attr("id"),TSYS::oscdID,"$"))); valAt(opt->attr("id")).at().setName(opt->text()); }
    else TTypeArchivator::cntrCmdProc(opt);
}

void ModArch::load_( )
{
    //Load parameters from command line
    if(SYS->cmdOptPresent("noArchLimit")) noArchLimit = true;
}

void ModArch::perSYSCall( unsigned int cnt )
{
    try {
	if(cnt%60) return;

	vector<string> a_list;
	time_t end_tm = time(NULL)+prmWait_TM;

	//Check message archivators
	messList(a_list);
	for(unsigned iA = 0; time(NULL) < end_tm && iA < a_list.size(); iA++)
	    if(messAt(a_list[iA]).at().startStat())
		try { messAt(a_list[iA]).at().checkArchivator(); }
		catch(TError &err) {
		    mess_err(err.cat.c_str(), "%s", err.mess.c_str());
		    mess_sys(TMess::Error, _("Error checking the message archiver '%s'."), a_list[iA].c_str());
		}

	//Check value archivators
	valList(a_list);
	for(unsigned iA = 0; time(NULL) < end_tm && iA < a_list.size(); iA++)
	    if(valAt(a_list[iA]).at().startStat())
		try { valAt(a_list[iA]).at().checkArchivator(); }
		catch(TError &err) {
		    mess_err(err.cat.c_str(), "%s", err.mess.c_str());
		    mess_sys(TMess::Error, _("Error checking the value archiver '%s'."), a_list[iA].c_str());
		}

	//Check for not presented files of the archive
	struct stat file_stat;
	TConfig cEl(&mod->packFE());
	cEl.cfgViewAll(false);
	for(int fldCnt = 0; time(NULL) < end_tm && TBDS::dataSeek(mod->filesDB(),mod->nodePath()+"Pack",fldCnt++,cEl); )
	    if(stat(cEl.cfg("FILE").getS().c_str(),&file_stat) != 0 || (file_stat.st_mode&S_IFMT) != S_IFREG) {
		if(!TBDS::dataDel(mod->filesDB(),mod->nodePath()+"Pack",cEl,TBDS::UseAllKeys|TBDS::NoException)) break;
		fldCnt--;
	    }
    } catch(TError &err) { mess_sys(TMess::Error, "%s", err.mess.c_str()); }
}

TMArchivator *ModArch::AMess( const string &iid, const string &idb )	{ return new ModMArch(iid,idb,&owner().messE()); }

TVArchivator *ModArch::AVal( const string &iid, const string &idb )	{ return new ModVArch(iid,idb,&owner().valE()); }
