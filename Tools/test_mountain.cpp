#include "../Source/KopemeKamo/Mountain.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace Mountain;

int main()
{
	static_assert(Power(0,0) == 1 && Goal == 100000000000LL);
	static_assert(Price(0,0) == Capacity(0));
	static_assert(Scoop(Goal-3, 1000) == 3 && Scoop(Goal,1) == 0);
	static_assert(Power(3,1) == 5 && Power(3,4) == 8);
	static_assert(Price(-1,0) == 0 && Price(4,0) == 0);
	assert(Face(0) - 180 <= 275 && Face(Goal) < Exit);
	for (int row = 0; row < 4; ++row)
	{
		for (int l=1; l<Limit(row); ++l) assert(Price(row,l)>Price(row,l-1));
		assert(!Price(row,Limit(row)));
	}
	struct Clod { Amount Value; int Carrier = -1; };
	Clod dirt[] = {{1},{2},{4}};
	Amount value = 0;
	assert(Count(dirt,0,&value)==0 && value==0);
	assert(Collect(dirt,0,0,1));
	assert(!Collect(dirt,0,1,1) && !Collect(dirt,1,0,1));
	assert(Collect(dirt,1,1,2) && Collect(dirt,2,1,2));
	assert(Count(dirt,1,&value)==2 && value==6);
	assert(Count(dirt,0,&value)==1 && value==1);
	int level=0;
	assert(!Buy(0,level,value) && level==0 && value==1);
	value=4;
	assert(Buy(0,level,value) && level==1 && value==0);
	for (int wins : {0,1,4,50,1000})
	{
		Amount dug=0, cash=0, spent=0;
		int levels[4]={}, digs=0, trips=0;
		while (dug<Goal)
		{
			Amount bag=0;
			for (int i=0; i<Capacity(levels[1]) && dug<Goal; ++i)
			{
				const Amount d=Scoop(dug,Power(levels[0],wins));
				assert(d>0 && Face(dug+d)>Face(dug));
				dug+=d;
				bag+=d;
				++digs;
			}
			assert(cash+spent+bag==dug);
			cash+=bag;
			++trips;
			for (int row : {0,1,2,3})
			{
				const Amount cost=Price(row,levels[row]);
				if (Buy(row,levels[row],cash)) spent+=cost;
			}
			assert(trips<100000 && cash>=0 && dug<=Goal);
		}
		assert(spent+cash == Goal);
		std::printf("wins=%d digs=%d trips=%d levels=%d/%d/%d/%d\n",wins,digs,trips,levels[0],levels[1],levels[2],levels[3]);
	}
}
