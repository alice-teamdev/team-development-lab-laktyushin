#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <signal.h>
#include <getopt.h>

int width = 0;
int name_w = 4;
volatile sig_atomic_t runnig = 1;
typedef struct Process_t
{
    int pid;
    int ppid;
    long int size;
    char state;
    char name[256];
    char cmd[61];
}Process;

void on_signal(int sig)
{
    runnig = 0;
}

int is_right(char* name)
{
    if(!name || name[0] == '\0')
        return 0;
    for(int i = 0; name[i] != '\0';i++)
        if(name[i]<'0' || name[i] > '9')
            return 0;
    return 1;
}

int status(int pid,Process *pr)
{
    char path[64];
    snprintf(path,sizeof(path),"/proc/%d/status",pid);
    FILE* file =  fopen(path,"r");
    if (file == NULL) return 1;
    char line[512]; 
    pr->name[0] = '\0';
    pr->state = '0';
    pr->ppid = 0;
    while (fgets(line,sizeof(line),file))
    {
        if(strncmp(line,"Name:",5) == 0)
            sscanf(line + 5,"%255s", pr->name);
        else if (strncmp(line,"State:",6) == 0)
            sscanf(line + 6," %c",&pr->state);
        else if (strncmp(line,"PPid:", 5) == 0)
            sscanf(line + 5, " %d", &pr->ppid);
        else if(strncmp(line,"VmRSS:",6) == 0)
            sscanf(line + 6, " %ld", &pr->size);
    }
    name_w = ((size_t)name_w <strlen(pr->name))?strlen(pr->name):(size_t)name_w;
    fclose(file);
    return 0; 
}

int cmd_line(int pid,Process* pr)
{
    char path[64];
    snprintf(path,sizeof(path),"/proc/%d/cmdline",pid);
    FILE* file = fopen(path,"rb");
    char buf[128];
    pr->cmd[0] = '\0';
    if(file == NULL)
    {
        snprintf(pr->cmd,sizeof(pr->cmd),"[%s]",pr-> name);
        return 1;
    }
    size_t last_bit = fread(buf,1,sizeof(buf)-1,file);
    if(!last_bit)
    {
        snprintf(pr->cmd,sizeof(pr->cmd),"[%s]",pr-> name);
        fclose(file);
        return 1;
    }
    for(size_t i = 0;i<last_bit;i++)
    {
        if(buf[i] == '\0')
        buf[i] = ' ';
    }
    buf[last_bit] = '\0';
    width  = ((size_t)width <strlen(buf))?strlen(buf):(size_t)width;
    snprintf(pr->cmd,sizeof(pr->cmd),"%s",buf);
    fclose(file);
    return 0;
}

int val_for_sort(const void *a,const void *b)
{
    const Process *x = a, *y =b;
    return x->pid - y->pid;
}

void make_branch(Process* arr, int sz, int PPID, int level)
{
    for(int i = 0; i < sz ; i++)
    {
        if(arr[i].ppid == PPID)
        {
            if(arr[i].state == 'T' || arr[i].state == 'Z')
            {
                printf("%*s %d %s [%c]\n",level*2,"",arr[i].pid,arr[i].name,arr[i].state);
                make_branch(arr,sz,arr[i].pid,level+1);
            }
            else
            {
                printf("%*s %d %s\n",level*2,"",arr[i].pid,arr[i].name);
                make_branch(arr,sz,arr[i].pid,level+1);
            }
        }
    }
}

void make_tree(Process* arr,int size)
{   
    for(int i = 0;i<size;i++)
    {
        int parent=0;    
        for (int  j = 0; j < size; j++)
        {
            if(i!=j && arr[j].pid == arr[i].ppid)
            {
                parent = 1;
                break;
            }
        }  
        if(arr[i].ppid == 0 || !parent)
        {
            if(arr[i].state == 'T' || arr[i].state == 'Z')
            {
                printf("%d %s [%c]\n",arr[i].pid,arr[i].name,arr[i].state);
                make_branch(arr,size,arr[i].pid,1);
            }
            else
            {
                printf("%d %s\n",arr[i].pid,arr[i].name);
                make_branch(arr,size,arr[i].pid,1);
            }
        }
    }
}

int refresh(int target_PID,char *target_status,int tree, int mode)
{
    DIR *proc_dir=opendir("/proc");
    
    if(proc_dir == NULL) 
    {
        if(mode) fprintf(stderr,"невозможно получить доступ к директории\n");    
        return 1;
    }

    Process* arr = NULL;
    width =0;
    name_w = 4;
    int cap = 0;
    int size = 0;
    int is_pid = 0;
    struct dirent *entry;
    while ((entry = readdir(proc_dir)) !=NULL)
    {
        if(!is_right(entry ->d_name)) continue;
        int pid = atoi(entry->d_name);
        Process pr = {0};
        pr.pid = pid;
        if(status(pid,&pr) != 0)continue;
        cmd_line(pid,&pr);
        if( cap == size)
        {
            cap = (cap == 0)?1:cap*2;
            arr = realloc(arr,sizeof(Process)*cap);
        }
        if(target_PID == pid) is_pid++;
        if(tree)
            arr[size++] = pr;
        else if(target_PID == -1 && target_status[0] == '\0')
            arr[size++] = pr;
        else if(target_PID == pr.pid && target_status[0] == '\0')
            arr[size++] = pr;
        else if(target_PID == -1 && strchr(target_status,pr.state))
            arr[size++] = pr;
        else if(target_PID == pr.pid && strchr(target_status,pr.state))
            arr[size++] = pr;
    }
    closedir(proc_dir);
    if(target_PID != -1 &&!is_pid && !tree)
    {
        if(mode) fprintf(stderr,"не существует процесса: %d\n",target_PID);
        free(arr);
        return 3;
    }
    qsort(arr,size,sizeof( *arr),val_for_sort);
    if(tree)
    {
        make_tree(arr,size);
        return 0;
    }
    if(mode)
    {
        printf("%7s %7s %c %10s %-*s %-*s\n","PID","PPID",'S',"RSS(Kib)",name_w,"NAME",width,"CMD");
        for(int i = 0; i<size;i++)
            printf("%7d %7d %c %10ld %-*s %-*s\n",arr[i].pid,arr[i].ppid,arr[i].state,arr[i].size,name_w,arr[i].name,width,arr[i].cmd);
        printf("Total: %d\n",size);
    }
    free(arr);
    return 0;
}

int main(int args,char *flags[])
{

    int opt;
    int target_PID = -1;
    char target_status[8] = {0};
    int tree = 0;
    int time = 0;

    static struct option long_opts[] = {
        {"version", no_argument, NULL, 'v'},
        {0, 0, 0, 0}
    };
    
    while((opt = getopt_long(args, flags, "p:s:w:tv", long_opts, NULL)) != -1)
    {
        switch (opt)
        {
	case 'v':
            puts("myps 1.0.0 (matvey, tumen)");
	    return 0;
        case 'p':
            target_PID = atoi(optarg);
            break;
        case 's':
            strncpy(target_status,optarg,sizeof(target_status)-1);
            target_status[sizeof(target_status) - 1] = '\0';
            break;
        case 't':
            tree = 1;
            break;
        case 'w':
            time = atoi(optarg);
            break;
        default:
            fprintf(stderr,"usage: %s [-s STATES] [-p PID] [-t] [-w SEC]\n",flags[0]);
            return 2;
            break;
        }
    }
    if(tree == 1)
    {
        int res = refresh(target_PID,target_status,tree,1);
        return res;
    }
    if(time == 0)
    {
        int res = refresh(target_PID,target_status,tree,1);
        return res;
    }
    if(refresh(target_PID, target_status, tree ,0) == 0)
    {    
        signal(SIGINT,on_signal);
        while (runnig)
        {
            printf("\033[H\033[J");
            fflush(stdout);
            refresh(target_PID,target_status,tree,1);
            sleep(time);
        }
        fprintf(stderr,"bye\n");
        return 130;
    }
    else
        return(refresh(target_PID,target_status,tree,1));
}
/* experimental */
/* experimental more */
