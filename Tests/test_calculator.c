#include "pocket_tools.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static void result(const char *s,int degrees,double expected)
{double actual=123;assert(Pocket_CalculateEx(s,degrees,&actual));assert(fabs(actual-expected)<1e-9*(1+fabs(expected)));}
int main(void)
{
    double value;char output[160];
    result("2+3*4",1,14);result("(2+3)*4",1,20);result("-2^2",1,-4);result("(-2)^2",1,4);
    result("2^3^2",1,512);result("2^-3",1,.125);result("sin(30)",1,.5);result("cos(60)",1,.5);
    result("tan(45)",1,1);result("sin(pi/2)",0,1);result("cos(pi)",0,-1);result("sqrt(81)+log(100)+ln(e)",1,12);
    result("1e-5*1E5",1,1);result("50%",1,.5);result("200*10%",1,20);result("(-0.5)^3",1,-.125);
    result("sin(cos(0)*30)",1,.5);result("1000000000000",1,1e12);
    result("sin(180)",1,0);result("cos(90)",1,0);result("1e-100*1e99",1,.1);
    assert(Pocket_CalculateEx("1e-14",1,&value)&&value>0&&fabs(value/1e-14-1)<1e-12);
    result("10^20",1,1e20);assert(!Pocket_Calculate("1e13",&value));
    const char *bad[]={"1/0","sqrt(-1)","log(0)","ln(-1)","tan(90)","0^-1","(-2)^0.5","2^1000","1e101","1e-","sin30","unknown(1)","2pi","()","1+","0^0","sin(1","(((((((((1)))))))))"};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);++i){value=765;assert(!Pocket_CalculateEx(bad[i],1,&value));assert(value==765);}
    char huge[100];memset(huge,'1',99);huge[99]=0;assert(!Pocket_Calculate(huge,&value));
    assert(Pocket_Tool(1,"100","",output,sizeof(output))&&!strcmp(output,"212 F"));
    assert(Pocket_Tool(2,"2.54","",output,sizeof(output))&&!strcmp(output,"1 inch"));
    assert(Pocket_Tool(4,"255","",output,sizeof(output))&&strstr(output,"000000FF"));
    assert(Pocket_Tool(6,"2024-02-28","2024-03-01",output,sizeof(output))&&strstr(output,"2 days"));
    assert(Pocket_Tool(7,"472","",output,sizeof(output))&&strstr(output,"4700 ohm"));
    puts("PASS calculator precedence, powers, DEG/RAD, functions, domains, bounded parsing and original tools");
}
